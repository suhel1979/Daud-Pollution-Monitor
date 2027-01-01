#pragma once
#include "OutdoorSettings.h"
#include "ReadingGuide.h"
#include "DevicePrefs.h"

namespace outdoors {
enum class Feed : unsigned char { None, Model, Station };
struct GeoChoice {double lat=0,lon=0;char city[48]{},region[40]{},country[32]{};};
struct StationChoice {char name[88]{};float km=0;int age=-1;uint32_t uid=0;};
enum class Query:uint8_t {None,Geocode,IndiaStations,USStations};
struct Catalog {
    uint32_t serial=0;
    Query kind=Query::None;
    bool busy=false;
    uint8_t count=0;
    char message[80]{};
    GeoChoice places[6]{};
    StationChoice stations[6]{};
};
struct Job {uint32_t serial=0;Query kind=Query::None;char query[100]{};};
struct Command {deviceprefs::Location config;uint32_t revision=0;};
struct Snapshot {
    uint32_t revision=0;
    char place[48]{}, station[88]{}, agency[104]{};
    char details[72]{}, indiaNote[72]{}, weatherNote[44]{};
    bool automatic=outsideSettings::USE_IP_LOCATION;
    bool enabled=false;
    Feed feed=Feed::None;
    int us=-1, india=-1;
    float temp=NAN, km=NAN, indiaKm=NAN;
    int64_t weatherTime=0, airTime=0, indiaTime=0;
    bool indiaPartial=false;
    Feed indiaFeed=Feed::None;
    char indiaStation[88]{}, indiaAgency[72]{};
    // One captured epoch per refresh of the LCD or web page.
    int64_t now=0;
    int age(int64_t stamp) const {return stamp<=0 || now<=0 ? -1 : int((now>stamp?now-stamp:0)/60);}
    bool fresh(int64_t stamp,int limit) const {
        return enabled && now>0 && stamp>0 && stamp<=now+600 && now-stamp<=limit*60;
    }
    bool hasTemp() const {return isfinite(temp)&&fresh(weatherTime,60);}
    bool hasUs() const {return us>=0 && fresh(airTime,feed==Feed::Station?180:90);}
    bool hasIndia() const {return india>=0 && fresh(indiaTime,indiaFeed==Feed::Station?180:90);}
    bool hasAir() const {return hasUs();}
    bool hasScale(bool usa) const {return usa?hasUs():hasIndia();}
    int scaleValue(bool usa) const {return usa?us:india;}
    Feed scaleFeed(bool usa) const {return usa?feed:indiaFeed;}
    int64_t scaleTime(bool usa) const {return usa?airTime:indiaTime;}
    const char *scaleStation(bool usa) const {return usa?station:indiaStation;}
    const char *scaleAgency(bool usa) const {return usa?agency:indiaAgency;}
    float scaleKm(bool usa) const {return usa?km:indiaKm;}
    bool scalePartial(bool usa) const {return !usa && indiaPartial;}
    guide::Rating scaleGrade(bool usa) const {
        int n=hasScale(usa)?scaleValue(usa):-1;
        return usa?guide::outsideAQI(n):guide::indiaAQI(n);
    }
    const char *scaleSource(bool usa) const {
        Feed f=scaleFeed(usa);
        if(!usa) return f==Feed::Station?(indiaPartial?"CPCB PM":"CPCB station"):f==Feed::Model?"CAMS model":"Unavailable";
        return f==Feed::Station?"WAQI station":f==Feed::Model?"CAMS model":"Unavailable";
    }
    const char *source() const {return scaleSource(true);}
    guide::Rating airGrade() const {return guide::outsideAQI(hasUs()?us:-1);}
    guide::Rating tempGrade() const {return guide::temperature(hasTemp()?temp:NAN,true);}
};
void begin();
void configure(const deviceprefs::Location &config,uint32_t revision);
bool ask(const Job &job);
bool pollCatalog(Catalog &out);
bool tick(Snapshot &out,room::Time now,bool online);
}
