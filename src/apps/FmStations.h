#pragma once

namespace fmStations {
constexpr int Capacity=32;
constexpr char Key[]="fmListV2";
struct Legacy { uint16_t frequency; char name[14]; };
struct Entry {
  uint16_t frequency; // 100 kHz units, 875..1080
  char name[14];
  uint8_t manual;
  uint8_t reserved;
};
static_assert(sizeof(Legacy)==16 && sizeof(Entry)==18,"Version the storage format");
struct List {
  uint16_t count;
  Entry entries[Capacity];
};
List db={};
const uint16_t& count=db.count;
const Entry (&entries)[Capacity]=db.entries;
bool readable=true;

bool valid(const List& list){
  if(list.count>Capacity)return false;
  int previous=874;
  for(int i=0;i<list.count;i++){
    const Entry& e=list.entries[i];
    if(e.frequency<=previous || e.frequency>1080 || e.manual>1 || e.reserved ||
       !memchr(e.name,0,sizeof(e.name)))return false;
    for(const char* p=e.name;*p;p++)if(*p<32 || *p>126)return false;
    previous=e.frequency;
  }
  return true;
}

size_t bytes(const List& list){return sizeof(list.count)+list.count*sizeof(Entry);}

bool readList(List& out){
  if(prefs.isKey(Key)){
    size_t n=prefs.getBytesLength(Key);
    return n>=sizeof(out.count) && n<=sizeof(out) && prefs.getBytes(Key,&out,n)==n &&
           valid(out) && bytes(out)==n;
  }
  // Treat unknown Issue 02 origins as manual. Migrate on the next real change.
  if(!prefs.isKey("fmListV1"))return true;
  Legacy old[Capacity];
  size_t n=prefs.getBytesLength("fmListV1");
  if(!n || n>sizeof(old) || n%sizeof(Legacy) || prefs.getBytes("fmListV1",old,n)!=n)return false;
  out.count=n/sizeof(Legacy);
  for(int i=0;i<out.count;i++){
    out.entries[i].frequency=old[i].frequency;
    memcpy(out.entries[i].name,old[i].name,sizeof(old[i].name));
    out.entries[i].manual=1;
  }
  return valid(out);
}

void load(){
  db={};
  readable=readList(db);
  if(!readable){db={};Serial.println("FM station storage invalid");}
}

bool commit(const List& next){
  if(!readable || !valid(next))return false;
  size_t n=bytes(next);
  if(!memcmp(&db,&next,n))return true;
  // Single NVS blob, including the empty list, so legacy data never resurfaces.
  if(prefs.putBytes(Key,&next,n)!=n)return false;
  db=next;
  return true;
}

int find(int frequency){
  for(int i=0;i<count;i++)if(entries[i].frequency==frequency)return i;
  return -1;
}

int adjacent(int frequency,bool up){
  if(!count)return -1;
  if(up){
    for(int i=0;i<count;i++)if(entries[i].frequency>frequency)return entries[i].frequency;
    return entries[0].frequency;
  }
  for(int i=count-1;i>=0;i--)if(entries[i].frequency<frequency)return entries[i].frequency;
  return entries[count-1].frequency;
}

int nearest(int frequency){
  int best=0;
  for(int i=1;i<count;i++)
    if(abs(entries[i].frequency-frequency)<abs(entries[best].frequency-frequency))best=i;
  return best;
}

const char* saveCurrent(int frequency,const char* name){
  if(!readable)return "Storage error";
  List next=db;
  int i=find(frequency);
  if(i>=0 && entries[i].manual)return "Already saved";
  if(i<0){
    if(count==Capacity)return "Station list full";
    i=next.count++;
    while(i && next.entries[i-1].frequency>frequency){
      next.entries[i]=next.entries[i-1];
      --i;
    }
    next.entries[i]={};
    next.entries[i].frequency=frequency;
  }
  next.entries[i].manual=1;
  if(name && *name && !next.entries[i].name[0])strlcpy(next.entries[i].name,name,sizeof(next.entries[i].name));
  return commit(next)?"Saved":"Storage error";
}

bool removeAt(int i){
  if(i<0 || i>=count)return false;
  List next=db;
  --next.count;
  for(;i<next.count;i++)next.entries[i]=entries[i+1];
  next.entries[next.count]={};
  return commit(next);
}

// Reserve all manual slots. Rank remaining channels by RSSI, then emit in
// frequency order. A scan never promotes a duplicate or drops a known name.
bool merge(const uint8_t* strength){
  int available=Capacity;
  for(int i=0;i<count;i++)available-=entries[i].manual;
  bool keep[206]={};
  while(available--){
    int best=-1;
    for(int c=0;c<206;c++){
      if(!strength[c] || keep[c] || (best>=0 && strength[c]<=strength[best]))continue;
      int old=find(875+c);
      if(old<0 || !entries[old].manual)best=c;
    }
    if(best<0)break;
    keep[best]=true;
  }
  List next={};
  for(int c=0;c<206;c++){
    int old=find(875+c);
    if(!keep[c] && !(old>=0 && entries[old].manual))continue;
    Entry& e=next.entries[next.count++];
    if(old>=0)e=entries[old];
    else e.frequency=875+c;
  }
  return commit(next);
}
}
