#pragma once
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
namespace deviceprefs {
constexpr char version[]="1.6";
constexpr char author[]="Suhel Daud";
inline bool printable(const char *s,size_t cap,bool required=false){
    const char *end=(const char*)memchr(s,0,cap);
    if(!end||(required&&end==s))return false;
    for(const char*p=s;p<end;++p)if(*p<32||*p>126)return false;
    return true;
}
inline bool coordOK(double lat,double lon){return isfinite(lat)&&isfinite(lon)&&lat>=-90&&lat<=90&&lon>=-180&&lon<=180;}
enum class Source:uint8_t{Nearest,Station,Model};
enum class Provider:uint8_t{India,US};
// Secrets are stored separately from the existing version-1 location blob.
struct ApiKeys {
    static constexpr size_t cap=161, bytes=2+2*cap;
    char waqi[cap]{},cpcb[cap]{};
    bool model=false;
    static bool token(const char *s,bool india=false){
        const char *end=(const char*)memchr(s,0,cap);
        if(!end)return false;
        size_t n=end-s;
        return n>=(india?8u:1u)&&strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==n;
    }
    bool hasWaqi()const{return token(waqi);}
    bool hasCpcb()const{return token(cpcb,true);}
    bool active()const{return hasWaqi()||hasCpcb()||model;}
    bool forceUS()const{return hasWaqi()&&!hasCpcb();}
    bool indoorUS(bool choice)const{return forceUS()||choice;}
    bool outdoorUS(bool indoor)const{return hasCpcb()?false:hasWaqi()?true:indoor;}
    bool usAllowed()const{return hasWaqi()||(model&&!hasCpcb());}
    bool indiaAllowed()const{return hasCpcb()||(model&&!hasWaqi());}
    bool valid()const{return (!waqi[0]||hasWaqi())&&(!cpcb[0]||hasCpcb());}
    bool set(bool india,const char *value){
        if(!value||!value[0]||strlen(value)>=cap)return false;
        char tmp[cap]{};snprintf(tmp,sizeof tmp,"%s",value);
        bool ok=token(tmp,india);
        if(ok){char *dst=india?cpcb:waqi;memset(dst,0,cap);memcpy(dst,tmp,cap);}
        memset(tmp,0,sizeof tmp);return ok;
    }
    void clear(bool india){memset(india?cpcb:waqi,0,cap);}
    void encode(uint8_t (&b)[bytes])const{
        memset(b,0,bytes);b[0]=1;b[1]=model?1:0;
        memcpy(b+2,waqi,cap);memcpy(b+2+cap,cpcb,cap);
    }
    bool decode(const uint8_t (&b)[bytes]){
        if(b[0]!=1||b[1]>1)return false;
        ApiKeys k;k.model=b[1];memcpy(k.waqi,b+2,cap);memcpy(k.cpcb,b+2+cap,cap);
        if(!memchr(k.waqi,0,cap)||!memchr(k.cpcb,0,cap)||!k.valid())return false;
        *this=k;return true;
    }
};
struct Location {
    ApiKeys api;
    // Coordinates remain in NVS and are never exposed through public /api/air.
    bool automatic=true;
    double lat=0,lon=0;
    char city[48]="",region[40]="",country[32]="";
    uint8_t refresh=15;
    Source source=Source::Nearest;
    Provider provider=Provider::India;
    char station[88]="";uint32_t uid=0;
    bool valid()const{
        return coordOK(lat,lon)&&(automatic||city[0])&&
            printable(city,sizeof city)&&printable(region,sizeof region)&&printable(country,sizeof country)&&
            printable(station,sizeof station)&&refresh>=1&&refresh<=60&&uint8_t(source)<=2&&uint8_t(provider)<=1&&
            (source!=Source::Station||(provider==Provider::India?station[0]!=0:uid>0));
    }
    void unpin(){source=Source::Nearest;station[0]=0;uid=0;}
    void normalize(){
        if((source==Source::Model&&!api.model)||
           (source==Source::Station&&(provider==Provider::US?(!api.hasWaqi()||api.hasCpcb()):!api.hasCpcb())))unpin();
    }
};
// Separately versioned connectivity/clock-display preferences. Legacy Wi-Fi
// credentials can be retained without automatically activating the radio.
struct Options {
    bool wifi=false, web=false, matter=false, clock24=false;
    int16_t utcMinutes=330;
    static constexpr size_t bytes=4;
    bool valid()const{return utcMinutes>=-720&&utcMinutes<=840&&utcMinutes%15==0;}
    void encode(uint8_t (&b)[bytes])const{
        b[0]=1;b[1]=(wifi?1:0)|(web?2:0)|(matter?4:0)|(clock24?8:0);
        uint16_t raw=uint16_t(utcMinutes);b[2]=uint8_t(raw);b[3]=uint8_t(raw>>8);
    }
    bool decode(const uint8_t (&b)[bytes]){
        if(b[0]!=1||(b[1]&~15u))return false;
        Options o;o.wifi=b[1]&1;o.web=b[1]&2;o.matter=b[1]&4;o.clock24=b[1]&8;
        o.utcMinutes=int16_t(uint16_t(b[2])|(uint16_t(b[3])<<8));
        if(!o.valid())return false;
        *this=o;return true;
    }
};
struct Config {
    Location location;
    bool fahrenheit=false,splash=true;
    uint8_t splashSeconds=3;
    int16_t offsetTenths=0;
    char name[33]="Daud Air Monitor";
    bool valid()const{return location.valid()&&splashSeconds>=1&&splashSeconds<=10&&
        offsetTenths>=-100&&offsetTenths<=100&&printable(name,sizeof name,true);}
    float offset()const{return offsetTenths/10.f;}
    float displayTemp(float c)const{return fahrenheit?c*1.8f+32.f:c;}
    const char *unit()const{return fahrenheit?"°F":"°C";}
    // Explicit format avoids serializing compiler padding, floating-point
    // representations or bools. Coordinate precision ~1 m.
    static constexpr size_t bytes=264;
    void encode(uint8_t (&b)[bytes])const{
        memset(b,0,sizeof b);b[0]=1;b[1]=(location.automatic?1:0)|(fahrenheit?2:0)|(splash?4:0);
        b[2]=location.refresh;b[3]=uint8_t(location.source);b[4]=uint8_t(location.provider);b[5]=splashSeconds;
        auto put=[&](int at,uint32_t n){for(int i=0;i<4;++i)b[at+i]=uint8_t(n>>(i*8));};
        put(6,uint32_t(int32_t(lround(location.lat*100000.))));put(10,uint32_t(int32_t(lround(location.lon*100000.))));
        put(14,location.uid);uint16_t off=uint16_t(offsetTenths);b[18]=uint8_t(off);b[19]=uint8_t(off>>8);
        snprintf((char*)b+20,48,"%s",location.city);snprintf((char*)b+68,40,"%s",location.region);
        snprintf((char*)b+108,32,"%s",location.country);snprintf((char*)b+140,88,"%s",location.station);
        snprintf((char*)b+228,33,"%s",name);
    }
    bool decode(const uint8_t (&b)[bytes]){
        if(b[0]!=1||(b[1]&~7u)||b[261]||b[262]||b[263])return false;
        Config n;auto get=[&](int at){uint32_t v=0;for(int i=0;i<4;i++)v|=uint32_t(b[at+i])<<(i*8);return v;};
        n.location.automatic=b[1]&1;n.fahrenheit=b[1]&2;n.splash=b[1]&4;
        n.location.refresh=b[2];n.location.source=Source(b[3]);n.location.provider=Provider(b[4]);n.splashSeconds=b[5];
        n.location.lat=int32_t(get(6))/100000.;n.location.lon=int32_t(get(10))/100000.;n.location.uid=get(14);
        n.offsetTenths=int16_t(uint16_t(b[18])|(uint16_t(b[19])<<8));
        memcpy(n.location.city,b+20,48);memcpy(n.location.region,b+68,40);memcpy(n.location.country,b+108,32);
        memcpy(n.location.station,b+140,88);memcpy(n.name,b+228,33);
        if(!n.valid())return false;
        *this=n;return true;
    }
};
inline bool parseCoords(const char *s,double &lat,double &lon){
    char *e=nullptr;lat=strtod(s,&e);if(e==s)return false;
    while(*e==' ')++e;if(*e++!=',')return false;
    const char *p=e;lon=strtod(p,&e);if(e==p)return false;
    while(*e==' ')++e;return !*e&&coordOK(lat,lon);
}
}
