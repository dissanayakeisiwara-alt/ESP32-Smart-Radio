#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>

// Confirm each segment on two separate broadcasts. Never publish a partial line.
struct RdsLine {
  char data[64];
  uint16_t seen, confirmed;
  void reset(){seen=confirmed=0;}
  bool put(unsigned idx,unsigned width,const char* bytes,unsigned limit,char* output){
    unsigned bit=1u<<idx, start=idx*width;
    if((seen&bit) && !memcmp(data+start,bytes,width))confirmed|=bit;
    else{
      // A changed segment invalidates other confirmations for this message.
      if(seen&bit)reset();
      memcpy(data+start,bytes,width);
      seen|=bit;
    }
    unsigned n=0;
    for(;n<limit;n++){
      if(!(confirmed&(1u<<(n/width))))return false;
      if(data[n]==13)break;
    }
    while(n && data[n-1]==' ')--n;
    bool changed=strlen(output)!=n || memcmp(output,data,n);
    memcpy(output,data,n);output[n]=0;
    reset();
    return changed;
  }
};
struct RdsFilter {
  RdsLine station,text;
  uint16_t pi,nextPi;
  int textMode;
  uint32_t last,groups,bad,io,psGroups,rtGroups;
  void reset(){*this=RdsFilter{};textMode=-1;}
  // Contiguous Si4703 registers 0A..0F in verbose RDS mode.
  void feed(const uint16_t *r,uint32_t now,char* ps,char* rt,char* rtB,char* ct){
    if((r[0]&0x8800)!=0x8800 || (groups && now-last<55))return;
    last=now;groups++;
    unsigned b=r[3],type=b>>12,ver=(b>>11)&1;
    bool needC=(!ver && (type==2 || type==4));
    if(!r[2] || (r[0]&0x400) || (r[1]&0x8000) ||
       (needC && (r[1]&0x2000)) || (r[1]&0x800)){bad++;return;}
    if(pi!=r[2]){
      if(nextPi!=r[2]){nextPi=r[2];return;}
      pi=r[2];station.reset();text.reset();textMode=-1;
      ps[0]=rt[0]=rtB[0]=ct[0]=0;
    }
    nextPi=0;
    if(type==4 && !ver){
      unsigned h=((r[4]&1)<<4)|(r[5]>>12),m=(r[5]>>6)&63,z=r[5]&31;
      if(h<24 && m<60)snprintf(ct,24,"%02u:%02u UTC %c%02u:%02u",h,m,(r[5]&32)?'-':'+',z/2,(z%2)*30);
      return;
    }
    if(type!=0 && type!=2)return;
    char part[4]={char(r[4]>>8),char(r[4]),char(r[5]>>8),char(r[5])};
    unsigned width=needC?4:2;
    for(unsigned i=4-width;i<4;i++){
      unsigned char c=part[i];
      if(type==2 && c==13){while(++i<4)part[i]=' ';break;}
      if(c<32 || c>126)part[i]=' ';
    }
    if(type==0){
      psGroups++;
      station.put(b&3,2,part+2,8,ps);
    }else{
      rtGroups++;
      int mode=ver*2+((b>>4)&1);
      if(mode!=textMode){textMode=mode;text.reset();rt[0]=rtB[0]=0;}
      text.put(b&15,width,part+4-width,width*16,ver?rtB:rt);
    }
  }
};
