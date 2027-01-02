#pragma once
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "Settings.h"
#include <stdlib.h>
#if defined(ARDUINO_ARCH_ESP32)
#include <esp_heap_caps.h>
#endif

namespace room {
using Time = uint64_t;   // milliseconds since boot
enum Field : uint8_t { PM1, PM25, PM4, PM10, RH, TEMP, VOC, NOX, CO2, FIELDS };
enum Mood : uint8_t { WAIT, HAPPY, NEUTRAL, SAD };
constexpr int SEVERE = 401;   // open-ended band, always render as "401+"
constexpr uint32_t PM_ERROR = (1UL<<21) | (1UL<<11) | (1UL<<4);
static_assert(settings::SMILE_TO >= 0 && settings::SMILE_TO < settings::NEUTRAL_TO &&
              settings::NEUTRAL_TO <= 400, "Check the face thresholds");
struct Values {
    float v[FIELDS];
    Values() { for (auto &x : v) x = NAN; }
    float operator[](int i) const { return v[i]; }
    float &operator[](int i) { return v[i]; }
    void mask(uint32_t flags) {
        if (flags & PM_ERROR) for (int i=0; i<4; ++i) v[i]=NAN;
        if (flags & (1u<<6)) v[RH]=v[TEMP]=NAN;
        if (flags & (1u<<7)) v[VOC]=v[NOX]=NAN;
        if (flags & ((1u<<9)|(1u<<12))) v[CO2]=NAN;
    }
};
inline uint8_t checkByte(const uint8_t *word) {
    uint8_t c = 0xff;
    for (int j=0; j<2; ++j) {
        c ^= word[j];
        for (int i=0; i<8; ++i) c = uint8_t((c<<1) ^ ((c&0x80) ? 0x31 : 0));
    }
    return c;
}
inline bool unpack(const uint8_t *bytes, size_t count, uint16_t *out, size_t words) {
    if (count != 3*words) return false;
    for (size_t i=0; i<words; ++i, bytes+=3) {
        if (checkByte(bytes) != bytes[2]) return false;
        out[i] = (uint16_t(bytes[0])<<8) | bytes[1];
    }
    return true;
}
inline Values decode(const uint16_t *w) {
    Values x;
    for (int i=0;i<4;++i) if (w[i]!=0xffff) x[i]=w[i]*0.1f;
    for (int i=4;i<8;++i) if (w[i]!=0x7fff)
        x[i]=static_cast<int16_t>(w[i]) / (i==TEMP ? 200.f : i==RH ? 100.f : 10.f);
    if (w[CO2] && w[CO2]!=0xffff) x[CO2]=w[CO2];
    // Zero is the gas-index algorithm's conditioning value.
    if (x[RH]<0 || x[RH]>100)x[RH]=NAN;
    if (x[VOC]<1 || x[VOC]>500) x[VOC]=NAN;
    if (x[NOX]<1 || x[NOX]>500) x[NOX]=NAN;
    return x;
}
// India PM breakpoint table. Round the input to a whole microgram per cubic metre.
// Use the stated lower/upper endpoints for each band. The final band has no upper
// concentration endpoint, so avoid extrapolating a spurious precise number.
inline int subIndex(float ug, bool fine) {
    if (!isfinite(ug) || ug<0) return -1;
    const int pm25[]={30,60,90,120,250}, pm10[]={50,100,250,350,430};
    const int *p=fine ? pm25 : pm10;
    const int hi[]={50,100,200,300,400};
    int c=int(lroundf(ug)), a=0, b=0;
    for (int i=0; i<5; ++i) {
        if (c<=p[i]) return b+int(lroundf(float((c-a)*(hi[i]-b))/(p[i]-a)));
        a=p[i]+1; b=hi[i]+1;
    }
    return SEVERE;
}
// US EPA breakpoints. PM2.5 uses the 2024 bands. The result is capped at 500.
inline int usSubIndex(float ug, bool fine) {
    if (!isfinite(ug) || ug<0) return -1;
    const float lo[][6]={{0.f,9.1f,35.5f,55.5f,125.5f,225.5f},{0.f,55.f,155.f,255.f,355.f,425.f}};
    const float hi[][6]={{9.f,35.4f,55.4f,125.4f,225.4f,325.4f},{54.f,154.f,254.f,354.f,424.f,604.f}};
    const int a0[]={0,51,101,151,201,301}, a1[]={50,100,150,200,300,500};
    int row=fine?0:1;
    if (ug>hi[row][5]) return 500;
    for (int i=0;i<6;++i) if (ug<=hi[row][i] || i==5) {
        float span=hi[row][i]-lo[row][i];
        float t=span>0 ? (ug-lo[row][i])/span : 1.f;
        if (t<0) t=0;
        if (t>1) t=1;
        return int(lroundf(a0[i]+t*(a1[i]-a0[i])));
    }
    return 500;
}
inline int usPair(float fine, float coarse) {
    int a=usSubIndex(fine,true), b=usSubIndex(coarse,false);
    if (a<0 || b<0) return -1;
    return a>=b ? a : b;
}
// CPCB National AQI sub-index. kind: 0 PM2.5, 1 PM10, 2 NO2, 3 O3, 4 CO mg/m³, 5 SO2, 6 NH3.
inline int cpcbSub(float c, int kind) {
    if (!isfinite(c) || c<0 || kind<0 || kind>6) return -1;
    const float lo[][6]={
        {0,31,61,91,121,251},{0,51,101,251,351,431},{0,41,81,181,281,401},
        {0,51,101,169,209,749},{0,1.1f,2.1f,10.1f,17.1f,34.1f},{0,41,81,381,801,1601},
        {0,201,401,801,1201,1801}};
    const float hi[][6]={
        {30,60,90,120,250,380},{50,100,250,350,430,510},{40,80,180,280,400,520},
        {50,100,168,208,748,1000},{1.f,2.f,10.f,17.f,34.f,50.f},{40,80,380,800,1600,2620},
        {200,400,800,1200,1800,2400}};
    const int a0[]={0,51,101,201,301,401}, a1[]={50,100,200,300,400,500};
    if (c>hi[kind][5]) return 500;
    for (int i=0;i<6;++i) if (c<=hi[kind][i] || i==5) {
        float span=hi[kind][i]-lo[kind][i];
        float t=span>0 ? (c-lo[kind][i])/span : 1.f;
        if (t<0) t=0;
        if (t>1) t=1;
        return int(lroundf(a0[i]+t*(a1[i]-a0[i])));
    }
    return 500;
}
inline int cpcbCombine(float pm25,float pm10,float no2,float o3,float co,float so2,float nh3,bool &partial) {
    const float v[]={pm25,pm10,no2,o3,co,so2,nh3};
    int best=-1, count=0, particles=0;
    for (int i=0;i<7;++i) {
        int s=cpcbSub(v[i],i);
        if (s<0) continue;
        ++count; if (i<2) ++particles;
        if (s>best) best=s;
    }
    partial=count<3;
    return particles && best>=0 ? best : -1;
}
inline int band(int n) { return n<0 ? -1 : n<=50 ? 0 : n<=100 ? 1 : n<=200 ? 2 : n<=300 ? 3 : n<=400 ? 4 : 5; }
inline const char* label(int n) {
    const char *labels[]={"Good","Satisfactory","Moderate","Poor","Very poor","Severe"};
    return n<0 ? "No estimate" : labels[band(n)];
}
inline Mood mood(int n) {
    return n<0 ? WAIT : n<=settings::SMILE_TO ? HAPPY : n<=settings::NEUTRAL_TO ? NEUTRAL : SAD;
}
inline const char* expression(int n) {
    const char* names[]={"wait","happy","neutral","sad"};
    return names[mood(n)];
}
struct View {
    Values raw;
    float fine=NAN, coarse=NAN;
    unsigned samples=0;
    int index=-1;
    const char *state="Starting";
    bool current=false;
    int dominant=-1;
    void calculate() {
        int a=subIndex(fine,true), b=subIndex(coarse,false);
        if (a<0 || b<0) { index=dominant=-1; return; }
        index=a>=b ? a : b;
        dominant=(a==b ? -1 : a>b ? int(PM25) : int(PM10));
    }
};
// Last 24 hours of completed 1-minute averages, in volatile PSRAM.
// No flash writes. Timestamped slots prevent stale values after gaps.
struct Minute {
    Time minute=0;
    double sum[FIELDS]={};
    uint16_t n[FIELDS]={};
    float value(int k) const { return n[k]>=30 ? float(sum[k]/n[k]) : NAN; }
};
struct History {
    static constexpr int minutes=1440, graphStep=5, graphPoints=minutes/graphStep;
    struct Record { uint32_t minute; float values[FIELDS]; };
    Record *slots=nullptr;
    Minute current;
    bool attempted=false, active=false;
    History()=default;
    History(const History&)=delete;
    History& operator=(const History&)=delete;
    ~History(){free(slots);}
    bool begin(){
        if(attempted)return slots!=nullptr;
        attempted=true;
#if defined(ARDUINO_ARCH_ESP32)
        slots=static_cast<Record*>(heap_caps_malloc(sizeof(Record)*minutes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
#else
        slots=static_cast<Record*>(malloc(sizeof(Record)*minutes));
#endif
        if(slots)for(int i=0;i<minutes;++i)slots[i].minute=UINT32_MAX;
        return slots!=nullptr;
    }
    void add(Time now,const Values &raw){
        if(!begin())return;
        const Time t=now/60000;
        if(!active||current.minute!=t){
            if(active){
                Record &r=slots[current.minute%minutes];
                r.minute=uint32_t(current.minute);
                for(int j=0;j<FIELDS;++j)r.values[j]=current.value(j);
            }
            current=Minute{};current.minute=t;active=true;
        }
        const int ids[]={PM25,PM10,CO2,TEMP,RH,NOX,VOC,PM1,PM4};
        for(int j=0;j<FIELDS;++j)if(isfinite(raw[ids[j]])){current.sum[j]+=raw[ids[j]];++current.n[j];}
    }
    float at(Time now,int column,int series)const{
        const Time end=now/60000;
        if(!slots||column<0||column>=minutes||series<0||series>=FIELDS||end<Time(minutes-column))return NAN;
        const Time t=end-minutes+column;
        if(active&&current.minute==t)return current.value(series);
        const Record &r=slots[t%minutes];
        return r.minute==t?r.values[series]:NAN;
    }
    // Five-minute display bins, aligned to the rolling 24-hour window.
    // Partial bins use available completed minutes; empty bins remain gaps.
    float graphAt(Time now,int column,int series)const{
        if(column<0||column>=graphPoints)return NAN;
        float sum=0;int n=0;
        for(int i=0;i<graphStep;++i){float v=at(now,column*graphStep+i,series);if(isfinite(v)){sum+=v;++n;}}
        return n?sum/n:NAN;
    }
};
struct Pair { Time when=0; float fine=NAN, coarse=NAN; };
struct Model {
    float temperatureOffset=0; // Celsius, applied only to the view
    Values latest;
    Pair window[64]; // the SEN66 samples at about 1 Hz
    unsigned cursor=0;
    History history;
    Time last=0;
    uint32_t flags=0;
    bool valid=false;
    const char *idle="Starting";
    void clear(const char *why) {
        valid=false; idle=why; cursor=0; latest=Values{};
        for(auto &p:window) p=Pair{};
    }
    void accept(Time now, Values r) {
        if(valid && now-last>5000) clear("Waiting");
        r.mask(flags);
        valid=true; last=now; latest=r;
        window[cursor]={now,r[PM25],r[PM10]};
        cursor=(cursor+1)%64;
        history.add(now,r);
    }
    View view(Time now) const {
        View v;
        if(!valid) { v.state=idle; return v; }
        if(now-last>5000) { v.state="No data"; return v; }
        v.current=true; v.raw=latest; v.raw.mask(flags);
        if(isfinite(v.raw[TEMP]))v.raw[TEMP]+=temperatureOffset;
        if(flags & PM_ERROR) { v.state="PM fault"; return v; }
        if(!isfinite(v.raw[PM25]) || !isfinite(v.raw[PM10])) { v.state="Waiting"; return v; }
        double a=0,b=0;
        for(const auto &p:window) if(now-p.when<60000 && isfinite(p.fine) && isfinite(p.coarse)) {
            a+=p.fine; b+=p.coarse; ++v.samples;
        }
        if (v.samples) {
            v.fine=float(a/v.samples); v.coarse=float(b/v.samples);
            v.calculate(); v.state=flags ? "Check sensor" : "Live";
        } else v.state="Waiting";
        return v;
    }
};
}
