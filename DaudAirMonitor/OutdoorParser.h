#pragma once
#include "OutdoorData.h"
#include <stdlib.h>
#include <time.h>
#define JSMN_STATIC
#define JSMN_STRICT
#define JSMN_PARENT_LINKS
#include "src/json/jsmn.h"

namespace outdoors {
struct Position {
    double lat=0,lon=0;
    char place[48]{}, region[40]{},country[32]{};
    bool valid=false;
};
inline bool coords(double lat,double lon) {
    return isfinite(lat)&&lat>=-90&&lat<=90&&isfinite(lon)&&lon>=-180&&lon<=180;
}
inline float distanceKm(double la,double lo,double a,double b) {
    constexpr double r=0.017453292519943295;
    double x=sin((la-a)*r*.5), y=sin((lo-b)*r*.5);
    return float(12742.0*asin(sqrt(fmin(1.,x*x+cos(la*r)*cos(a*r)*y*y))));
}
inline bool sameText(const char *a,const char *b) {
    if(!a||!b) return false;
    while(*a && *b) {
        unsigned char x=*a++, y=*b++;
        if(x>='A'&&x<='Z') x+=32;
        if(y>='A'&&y<='Z') y+=32;
        if(x!=y) return false;
    }
    return !*a && !*b;
}
// CPCB filters on the city spelling in the bulletin, not the ISP's wording.
inline bool cpcbCity(const char *in,char *out,size_t n) {
    if(!in||!out||n<8) return false;
    const char *city=nullptr;
    if(sameText(in,"New Delhi")||sameText(in,"Delhi")||sameText(in,"National Capital Territory of Delhi")||sameText(in,"South Delhi")||sameText(in,"Central Delhi")||sameText(in,"North Delhi")||sameText(in,"East Delhi")||sameText(in,"West Delhi")||sameText(in,"South West Delhi")||sameText(in,"North West Delhi")||sameText(in,"North East Delhi")||sameText(in,"South East Delhi")||sameText(in,"Shahdara")) city="Delhi";
    else if(sameText(in,"Gurgaon")||sameText(in,"Gurugram")) city="Gurugram";
    else if(sameText(in,"Bangalore")||sameText(in,"Bengaluru")) city="Bengaluru";
    else if(sameText(in,"Bombay")||sameText(in,"Mumbai")) city="Mumbai";
    else if(sameText(in,"Calcutta")||sameText(in,"Kolkata")) city="Kolkata";
    else if(sameText(in,"Madras")||sameText(in,"Chennai")) city="Chennai";
    else {
        size_t len=strlen(in);
        if(len<2||len>32) return false;
        for(size_t i=0;i<len;++i) {
            unsigned char c=in[i];
            if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||c==' '||c=='-'||c=='.')) return false;
        }
        city=in;
    }
    snprintf(out,n,"%s",city);
    return out[0]!=0;
}
// Convert a station timestamp with its own explicit UTC offset. No reliance on
// the ESP32's local timezone. Support both ISO and separate 's' / 'tz' fields.
inline int64_t stationTime(const char *s) {
    int y,m,d,h,mi,sec,used=0;
    if(!s || strlen(s)<20 || (s[10]!='T' && s[10]!=' '))return 0;
    if(sscanf(s,"%4d-%2d-%2d%*c%2d:%2d:%2d%n",&y,&m,&d,&h,&mi,&sec,&used)!=6 ||
       used!=19 || y<2020 || y>2100 || m<1||m>12||d<1||h<0||h>23||mi<0||mi>59||sec<0||sec>59)return 0;
    int months[]={31,(y%4==0&&y!=2100)?29:28,31,30,31,30,31,31,30,31,30,31};
    if(d>months[m-1])return 0;
    const char *zone=s+used;
    if(*zone=='.'){zone++;while(*zone>='0'&&*zone<='9')++zone;}
    int off=0;
    if(strcmp(zone,"Z")) {
        int hour=0,minute=0;
        if((*zone!='-'&&*zone!='+') || strlen(zone)!=6 ||
           sscanf(zone+1,"%2d:%2d",&hour,&minute)!=2 || hour<0 || hour>14 || minute<0 || minute>59)return 0;
        off=(hour*3600+minute*60)*(*zone=='-'?-1:1);
    }
    int64_t days=d-1;
    for(int yy=1970;yy<y;yy++)days+=365+(yy%4==0);
    for(int mo=1;mo<m;mo++)days+=months[mo-1];
    return days*86400+h*3600+mi*60+sec-off;
}
// CPCB live rows are stamped in India Standard Time, without a zone field.
inline int64_t indiaStamp(const char *s) {
    int d,m,y,h,mi,sec;
    if(!s)return 0;
    if(s[0]&&strlen(s)>=19&&s[4]=='-'){
        int64_t zoned=stationTime(s);if(zoned)return zoned;
        if(sscanf(s,"%4d-%2d-%2d%*c%2d:%2d:%2d",&y,&m,&d,&h,&mi,&sec)!=6)return 0;
    }else if(sscanf(s,"%2d-%2d-%4d %2d:%2d:%2d",&d,&m,&y,&h,&mi,&sec)!=6)return 0;
    char iso[32];
    snprintf(iso,sizeof iso,"%04d-%02d-%02dT%02d:%02d:%02d+05:30",y,m,d,h,mi,sec);
    return stationTime(iso);
}
// Bound memory even if an upstream server replies with an error page.
// Remote strings are shortened to display-safe characters before use.
struct Document {
    static constexpr int Max=65536;
    char body[Max+1];
    jsmntok_t tok[4096];
    int count=0;
    size_t used=0;
    bool overflow=false;
    void reset(){used=0;count=0;overflow=false;}
    void append(const char* p,size_t n){
        if(n>Max-used){overflow=true;return;}
        if(n)memcpy(body+used,p,n);
        used+=n;
    }
    bool parse(){
        if(!used||overflow||memchr(body,0,used))return false;
        body[used]=0;
        jsmn_parser parser;jsmn_init(&parser);
        count=jsmn_parse(&parser,body,used,tok,sizeof(tok)/sizeof(tok[0]));
        if(count<1||tok[0].type!=JSMN_OBJECT)return false;
        for(int i=tok[0].end;i<int(used);++i)if(body[i]>' ')return false;
        return true;
    }
    bool equal(int i,const char *s)const {
        return i>=0&&i<count&&size_t(tok[i].end-tok[i].start)==strlen(s)&&
            !memcmp(body+tok[i].start,s,strlen(s));
    }
    int key(int parent,const char *name)const {
        if(parent<0||parent>=count||tok[parent].type!=JSMN_OBJECT)return -1;
        for(int i=parent+1;i+1<count&&tok[i].start<tok[parent].end;i++) {
            if(tok[i].parent==parent&&tok[i].type==JSMN_STRING&&tok[i+1].parent==i&&equal(i,name))
                return i+1;
        }
        return -1;
    }
    int at(int id,int nth)const{
        if(id<0||id>=count||tok[id].type!=JSMN_ARRAY)return -1;
        for(int i=id+1;i<count&&tok[i].start<tok[id].end;++i)
            if(tok[i].parent==id && nth--==0)return i;
        return -1;
    }
    double number(int id)const {
        if(id<0||id>=count||tok[id].type!=JSMN_PRIMITIVE)return NAN;
        int n=tok[id].end-tok[id].start;
        if(n<1||n>=32)return NAN;
        char t[32];memcpy(t,body+tok[id].start,n);t[n]=0;
        char *end=nullptr;
        double value=strtod(t,&end);
        return end==t+n&&isfinite(value)?value:NAN;
    }
    double numberish(int id) const {
        double v=number(id);
        if(isfinite(v)) return v;
        if(id<0||id>=count||tok[id].type!=JSMN_STRING) return NAN;
        int n=tok[id].end-tok[id].start;
        if(n<1||n>=32) return NAN;
        char t[32];memcpy(t,body+tok[id].start,size_t(n));t[n]=0;
        if(!strcmp(t,"NA")||!strcmp(t,"na")) return NAN;
        char *end=nullptr;
        v=strtod(t,&end);
        return end==t+n&&isfinite(v)?v:NAN;
    }
    template<size_t N> bool copy(int id,char (&dst)[N])const {
        dst[0]=0;
        if(id<0||id>=count||tok[id].type!=JSMN_STRING)return false;
        size_t j=0;
        for(int i=tok[id].start;i<tok[id].end && j<N-1;i++){
            unsigned char c=body[i];
            if(c=='\\'&&i+1<tok[id].end) {
                ++i;
                if(body[i]=='u' && i+4<tok[id].end)i+=4;
                c=' ';
            }
            if(c<32||c>126||c=='<'||c=='>'||c=='"'||c=='&')c=' ';
            if(c==' ' && (!j||dst[j-1]==' '))continue;
            dst[j++]=char(c);
        }
        if(j&&dst[j-1]==' ')--j;
        dst[j]=0;return j>0;
    }
    bool location(Position &p)const {
        int ok=key(0,"success");
        if(ok<0||tok[ok].type!=JSMN_PRIMITIVE||!equal(ok,"true"))return false;
        double lat=number(key(0,"latitude")),lon=number(key(0,"longitude"));
        if(!coords(lat,lon))return false;
        p.lat=lat;p.lon=lon;p.valid=true;
        if(!copy(key(0,"city"),p.place) && !copy(key(0,"region"),p.place))
            snprintf(p.place,sizeof p.place,"Approximate location");
        copy(key(0,"region"),p.region);copy(key(0,"country"),p.country);
        return true;
    }
    bool geocode(Catalog &cat,const char *countryFilter="")const {
        const int rows=key(0,"results");
        for(int i=0;i<40&&cat.count<6;i++){
            int row=at(rows,i);if(row<0)break;
            GeoChoice item;
            item.lat=number(key(row,"latitude"));item.lon=number(key(row,"longitude"));
            if(!coords(item.lat,item.lon)||!copy(key(row,"name"),item.city))continue;
            copy(key(row,"admin1"),item.region);copy(key(row,"country"),item.country);
            char code[4]{};copy(key(row,"country_code"),code);
            if(countryFilter[0]&&!sameText(countryFilter,item.country)&&!sameText(countryFilter,code))continue;
            cat.places[cat.count++]=item;
        }
        return cat.count>0;
    }
    static void insertStation(Catalog &cat,const StationChoice &item){
        for(unsigned i=0;i<cat.count;i++)if(item.uid?cat.stations[i].uid==item.uid:!strcmp(cat.stations[i].name,item.name))return;
        unsigned i=0;while(i<cat.count&&(isfinite(cat.stations[i].km)?cat.stations[i].km:1e8f)<=(isfinite(item.km)?item.km:1e8f))++i;
        if(i>=6)return;
        if(cat.count<6)++cat.count;
        for(unsigned j=cat.count-1;j>i;--j)cat.stations[j]=cat.stations[j-1];
        cat.stations[i]=item;
    }
    double pollutantAverage(int row)const{
        double v=numberish(key(row,"avg_value"));
        return isfinite(v)&&v>=0?v:numberish(key(row,"pollutant_avg"));
    }
    bool cpcbRows()const{
        return equal(key(0,"status"),"ok")||equal(key(0,"status"),"success")||
            (key(0,"status")<0&&key(0,"records")>=0);
    }
    int cpcbCount()const{return children(key(0,"records"));}
    float cpcbDistance(int row,const Position &pos,const char *city)const{
        double lat=numberish(key(row,"latitude")),lon=numberish(key(row,"longitude"));
        if(coords(lat,lon))return distanceKm(pos.lat,pos.lon,lat,lon);
        // Legacy CPCB records omit coordinates. Only accept a confirmed city match.
        char rowCity[48]{},normalized[40]{};
        if(city&&copy(key(row,"city"),rowCity)&&cpcbCity(rowCity,normalized,sizeof normalized)&&sameText(city,normalized))return NAN;
        return 1e9f;
    }
    bool cpcbCatalog(Catalog &cat,const Position &pos,const Snapshot &out,const char *city=nullptr)const{
        if(!cpcbRows())return false;
        const int rows=key(0,"records");
        for(int i=0;i<children(rows);i++){
            const int row=at(rows,i);StationChoice item;char stamp[40]{},id[16]{};
            if(!copy(key(row,"station"),item.name)||!copy(key(row,"last_update"),stamp)||
               !copy(key(row,"pollutant_id"),id)||(strcmp(id,"PM2.5")&&strcmp(id,"PM10")))continue;
            double avg=pollutantAverage(row);if(!isfinite(avg)||avg<0||avg>2000)continue;
            int64_t time=indiaStamp(stamp);if(!out.fresh(time,180))continue;
            item.km=cpcbDistance(row,pos,city);item.age=out.age(time);
            if(!isfinite(item.km)||item.km<=outsideSettings::MAX_STATION_KM)insertStation(cat,item);
        }
        return cat.count>0;
    }
    bool waqiCatalog(Catalog &cat,const Position &pos)const{
        if(!equal(key(0,"status"),"ok"))return false;
        const int rows=key(0,"data");
        for(int i=0;i<children(rows);i++){
            const int row=at(rows,i);StationChoice item;
            double lat=number(key(row,"lat")),lon=number(key(row,"lon")),uid=number(key(row,"uid"));
            if(!coords(lat,lon)||!isfinite(uid)||uid<1||uid>2147483647||!copy(key(key(row,"station"),"name"),item.name))continue;
            item.uid=uint32_t(uid);item.km=distanceKm(pos.lat,pos.lon,lat,lon);
            if(item.km<=outsideSettings::MAX_STATION_KM)insertStation(cat,item);
        }
        return cat.count>0;
    }
    int children(int id) const {
        if(id<0 || id>=count || (tok[id].type!=JSMN_ARRAY && tok[id].type!=JSMN_OBJECT)) return 0;
        int n=0;
        for(int i=id+1;i<count && tok[i].start<tok[id].end;++i)
            if(tok[i].parent==id) ++n;
        return n;
    }
    bool modelIndia(Snapshot &out) const {
        int c=key(0,"current");
        double t=number(key(c,"time"));
        if(!isfinite(t) || !out.fresh(int64_t(t),90)) return false;
        float co=float(number(key(c,"carbon_monoxide")));
        if(isfinite(co)) co/=1000.f;
        bool partial=false;
        int idx=room::cpcbCombine(float(number(key(c,"pm2_5"))),float(number(key(c,"pm10"))),
            float(number(key(c,"nitrogen_dioxide"))),float(number(key(c,"ozone"))),
            co,float(number(key(c,"sulphur_dioxide"))),NAN,partial);
        if(idx<0) return false;
        out.india=idx; out.indiaTime=int64_t(t); out.indiaFeed=Feed::Model;
        out.indiaKm=NAN; out.indiaPartial=partial;
        out.indiaStation[0]=out.indiaAgency[0]=0;
        return true;
    }
    struct Pick { bool ok=false; float km=1e9f; char name[88]{}; char stamp[40]{}; float pm25=NAN,pm10=NAN; };
    bool nearestStation(Pick &best,const Position &pos,const Snapshot &out,const char *selected=nullptr,const char *city=nullptr) const {
        if(!cpcbRows() || !pos.valid) return false;
        int rows=key(0,"records");
        int n=children(rows);
        for(int i=0;i<n;++i) {
            int row=at(rows,i);
            char id[16]{},when[40]{},name[88]{};
            if(!copy(key(row,"pollutant_id"),id)||(strcmp(id,"PM2.5")&&strcmp(id,"PM10")))continue;
            double avg=pollutantAverage(row);
            if(!isfinite(avg)||avg<0||avg>2000)continue;
            if(!copy(key(row,"last_update"),when)||!copy(key(row,"station"),name))continue;
            if(selected&&selected[0]&&strcmp(selected,name))continue;
            int64_t measured=indiaStamp(when);
            if(!out.fresh(measured,180))continue;
            float km=cpcbDistance(row,pos,city);
            if(isfinite(km)&&km>outsideSettings::MAX_STATION_KM)continue;
            float rank=isfinite(km)?km:1e8f, old=isfinite(best.km)?best.km:1e8f;
            if(best.ok&&rank>=old)continue;
            best.ok=true;best.km=km;best.pm25=NAN;best.pm10=NAN;
            if(!strcmp(id,"PM2.5"))best.pm25=float(avg);else best.pm10=float(avg);
            snprintf(best.name,sizeof best.name,"%s",name);
            snprintf(best.stamp,sizeof best.stamp,"%s",when);
        }
        return best.ok;
    }
    bool applyStation(Snapshot &out,const Pick &pick) const {
        int64_t measured=indiaStamp(pick.stamp);
        if(!pick.ok || !out.fresh(measured,180) || !cpcbRows())return false;
        int rows=key(0,"records");
        int n=children(rows);
        float pm25=pick.pm25,pm10=pick.pm10,no2=NAN,o3=NAN,co=NAN,so2=NAN,nh3=NAN;
        int64_t stamps[7]={isfinite(pm25)?measured:0,isfinite(pm10)?measured:0,0,0,0,0,0};
        for(int i=0;i<n;++i) {
            int row=at(rows,i);
            char id[16]{},name[88]{},when[40]{};
            if(!copy(key(row,"station"),name)||strcmp(name,pick.name)||!copy(key(row,"pollutant_id"),id)||!copy(key(row,"last_update"),when))continue;
            int64_t t=indiaStamp(when);if(!out.fresh(t,180))continue;
            double avg=pollutantAverage(row);
            if(!isfinite(avg)||avg<0)continue;
            float v=float(avg);int j=-1;float *value=nullptr;
            if(!strcmp(id,"PM2.5")){j=0;value=&pm25;}
            else if(!strcmp(id,"PM10")){j=1;value=&pm10;}
            else if(!strcmp(id,"NO2")){j=2;value=&no2;}
            else if(!strcmp(id,"OZONE")||!strcmp(id,"O3")){j=3;value=&o3;}
            else if(!strcmp(id,"CO")){j=4;value=&co;v=v>50.f?v/1000.f:v;}
            else if(!strcmp(id,"SO2")){j=5;value=&so2;}
            else if(!strcmp(id,"NH3")){j=6;value=&nh3;}
            if(value&&t>=stamps[j]){*value=v;stamps[j]=t;}
        }
        bool partial=false;
        int idx=room::cpcbCombine(pm25,pm10,no2,o3,co,so2,nh3,partial);
        if(idx<0)return false;
        // The aggregate is no newer than its oldest participating pollutants.
        for(int j=0;j<7;++j)if(stamps[j]>0&&stamps[j]<measured)measured=stamps[j];
        out.india=idx;out.indiaTime=measured;out.indiaFeed=Feed::Station;
        out.indiaKm=pick.km;out.indiaPartial=partial;
        snprintf(out.indiaStation,sizeof out.indiaStation,"%s",pick.name);
        snprintf(out.indiaAgency,sizeof out.indiaAgency,"Central Pollution Control Board");
        return true;
    }
    bool model(Snapshot &out,bool weather)const {
        int c=key(0,"current");
        double t=number(key(c,"time"));
        double v=number(key(c,weather?"temperature_2m":"us_aqi"));
        if(!isfinite(v)||!isfinite(t)||t<1577836800.||t>4102444800.||
           !out.fresh(int64_t(t),weather?60:90))return false;
        if(weather) {
            if(v < -100 || v>70)return false;
            out.temp=float(v);out.weatherTime=int64_t(t);out.weatherNote[0]=0;
        } else {
            if(v<0 || v>2000)return false;
            out.us=int(lround(v));out.airTime=int64_t(t);
            out.feed=Feed::Model;out.km=NAN;
            out.station[0]=out.agency[0]=0;
        }
        return true;
    }
    bool station(Snapshot &out,const Position &pos)const {
        if(!equal(key(0,"status"),"ok"))return false;
        int data=key(0,"data"),city=key(data,"city"),pt=key(city,"geo"),stamp=key(data,"time");
        double aqi=number(key(data,"aqi")),lat=number(at(pt,0)),lon=number(at(pt,1));
        if(!pos.valid||!coords(lat,lon)||!isfinite(aqi)||aqi<0||aqi>2000)return false;
        float km=distanceKm(pos.lat,pos.lon,lat,lon);
        if(km>outsideSettings::MAX_STATION_KM)return false;
        char iso[56]{},label[88]{},agency[104]{};
        copy(key(stamp,"iso"),iso);
        int64_t measured=stationTime(iso);
        if(!measured){
            char local[26]{},zone[12]{};
            if(copy(key(stamp,"s"),local)&&copy(key(stamp,"tz"),zone)) {
                snprintf(iso,sizeof iso,"%s%s",local,zone);
                measured=stationTime(iso);
            }
        }
        if(!out.fresh(measured,180)||!copy(key(city,"name"),label))return false;
        int credits=key(data,"attributions");
        for(int i=0;i<12;i++) {
            int agencyId=at(credits,i);
            if(agencyId<0)break;
            char org[104]{};
            if(!copy(key(agencyId,"name"),org)||strstr(org,"World Air Quality Index")||strstr(org,"WAQI"))continue;
            if(!agency[0])snprintf(agency,sizeof agency,"%s",org);
            else if(strlen(agency)+strlen(org)+4<sizeof agency) {
                strcat(agency," / ");strcat(agency,org);
            }
        }
        if(!agency[0])return false;
        out.feed=Feed::Station;out.airTime=measured;out.us=int(lround(aqi));out.km=km;
        strcpy(out.station,label);strcpy(out.agency,agency);out.details[0]=0;
        return true;
    }
};
}
