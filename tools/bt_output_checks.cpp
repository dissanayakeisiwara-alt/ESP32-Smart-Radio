// Single-threaded worker harness. The fake driver records actual write requests.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <atomic>
template<class T>T min(T a,T b){return a<b?a:b;}
template<class T>T max(T a,T b){return a>b?a:b;}
struct Queue {
  unsigned n,size,read=0,count=0;
  unsigned char bytes[9000];
} queues[2];
using QueueHandle_t=Queue*;
using TaskHandle_t=void*;
using esp_err_t=int;
enum {pdTRUE=1,pdPASS=1,ESP_OK=0,I2S_BITS_PER_SAMPLE_16BIT=16,I2S_CHANNEL_STEREO=2};
int pdMS_TO_TICKS(int t){return t;}
void vQueueDelete(Queue*){}
void vTaskDelete(void*){}
void vTaskDelay(int){}
void (*task)(void*);
void* context;
int xTaskCreate(void (*f)(void*),const char*,int,void* arg,int,void** out){
  task=f;context=*out=arg;return pdPASS;
}
Queue* xQueueCreate(unsigned n,unsigned size){
  Queue* q=&queues[n==16?0:1];
  assert(n*size<=sizeof(q->bytes));
  q->size=size;q->n=n;q->read=q->count=0;return q;
}
bool xQueueSend(Queue* q,const void* data,int timeout){
  assert(timeout==0);
  if(q->count==q->n)return false;
  memcpy(q->bytes+((q->read+q->count++)%q->n)*q->size,data,q->size);return true;
}
void onIdle();
bool xQueueReceive(Queue* q,void* data,int timeout){
  if(!q->count){if(timeout)onIdle();return false;}
  memcpy(data,q->bytes+(q->read++%q->n)*q->size,q->size);--q->count;return true;
}
struct BluetoothA2DPOutputLegacy {
  int i2s_port=0;
  struct {unsigned sample_rate=44100;} i2s_config;
  virtual bool begin(){return true;}
  virtual void end(){}
  virtual void set_output_active(bool){}
  virtual void set_sample_rate(int){}
  virtual size_t write(const uint8_t*,size_t){abort();}
};
unsigned frames,peak;
bool fail,expectMusic;
int i2s_set_clk(int port,unsigned hz,int bits,int channels){
  assert(!port && hz==48000 && bits==16 && channels==2);
  return ESP_OK;
}
int i2s_write(int port,const void* data,size_t bytes,size_t* written,int timeout){
  assert(!port && timeout && !(bytes%4));
  auto p=(const int16_t*)data;
  if(fail){*written=0;return -9;}
  for(unsigned i=0;i<bytes/2;i+=2){
    if(expectMusic)assert(p[i]==1234 && p[i+1]==-2345);
    else assert(p[i]==p[i+1]);
    peak=max(peak,unsigned(abs(p[i])));
  }
  frames+=bytes/4;*written=bytes;return ESP_OK;
}
#include "../src/apps/BtOutput.h"
using radioBT::output;
// Exercise ten genuine edges with a single worker, queue and driver lifetime.
radioBT::Session session;
uint8_t phone[6]={7},missing[6]={};
int cycles=0,edges=0,completed=0;
bool omitAddress=false;
int recoveryStep=0;
void recovery(){
  char line[160];
  bool failed=false,finished=false;
  while(output.diagnostic(line,sizeof(line))){
    if(strstr(line,"write error"))failed=true;
    if(strstr(line,"playback completed"))finished=true;
  }
  int16_t song[]={1234,-2345};
  switch(recoveryStep++){
    case 1:
      fail=true;output.link(1,true);break;
    case 2:
      assert(failed && !finished && frames==0);
      fail=false;output.link(2,false);break;
    case 3:
      assert(finished && frames==35280 && peak==8979);
      output.link(3,true);break;
    case 4:
      assert(finished && frames==70560);
      expectMusic=true;
      output.write((const uint8_t*)song,sizeof(song));break;
    case 5:
      assert(frames==70561);
      // Drop old-session audio already queued when the phone disconnects.
      output.write((const uint8_t*)song,sizeof(song));
      expectMusic=false;
      output.link(4,false);break;
    case 6:
      assert(finished && frames==105841);
      output.gain(false,false,15);output.link(5,true);break;
    case 7:
      output.gain(true,true,15);output.link(6,false);break;
    case 8:
      assert(!finished && frames==105841);
      output.gain(true,false,15);output.link(7,true);break;
    case 9:
      assert(finished && frames==141121);
      output.stop();output.link(8,false);break;
    default:assert(false);
  }
}
void checkRecovery(){
  frames=peak=0;recoveryStep=1;
  assert(output.prepare() && output.begin());
  output.gain(true,false,15);task(context);
  assert(recoveryStep==10 && frames==141121);
  recoveryStep=0;
  puts("Worker recovery, disconnect during music, suppression and exit passed");
}
void onIdle(){
  if(recoveryStep){recovery();return;}
  if(!cycles){output.stop();return;}
  char line[160];
  while(output.diagnostic(line,sizeof(line))){
    if(strstr(line,"playback completed")){
      assert(strstr(line,"samples/ch=35280"));
      ++completed;
    }
  }
  if(edges==10){output.stop();return;}
  bool up=edges%2==0;
  auto peer=!up && omitAddress?missing:phone;
  if(session.link(up,peer,edges*1500))output.link(session.serial,up);
  assert(!session.link(up,peer,edges*1500+1));
  ++edges;
}
void checkCycles(bool missingAddress){
  session=radioBT::Session{};
  omitAddress=missingAddress;edges=completed=0;cycles=1;
  assert(output.prepare() && output.begin());
  output.gain(true,false,15);
  output.set_output_active(false);
  task(context);
  printf("Five cycles, missing address=%d, accepted=%u completed=%d\n",
         missingAddress,session.serial,completed);
  fflush(stdout);
  assert(session.serial==10 && completed==10);
  cycles=0;
}
void run(bool up,int gain,const char* status,unsigned count,unsigned limit){
  assert(output.prepare() && output.begin());
  output.set_output_active(false);
  output.gain(true,false,gain);
  if(up)output.set_sample_rate(48000);
  frames=peak=0;
  if(expectMusic){
    output.link(1,true);
    int16_t song[]={1234,-2345};
    output.write((const uint8_t*)song,sizeof(song));
  }
  output.request(up);
  task(context);
  assert(frames==count && peak==limit);
  char line[128];bool found=false;
  while(output.diagnostic(line,sizeof(line))){
    printf("%s",line);
    if(strstr(line,status))found=true;
  }
  assert(found);
}
int main(){
  checkCycles(false);checkCycles(true);checkRecovery();
  run(false,15,"completed",35280,8979);
  run(true,15,"completed",38400,10500);
  run(true,0,"VOL 0",0,0);
  fail=true;run(true,15,"write error",0,0);
  fail=false;expectMusic=true;output.percent=0;
  run(false,15,"gain 0",1,1234);
  puts("Output worker checks passed");
}
