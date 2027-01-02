#pragma once
#include "OutdoorData.h"
#include <stdarg.h>

namespace room {
// Provider text is quoted before serialization. No location coordinates are exposed.
// No SSIDs, login details or browser-supplied strings ever enter the JSON.
struct Json {
    char data[16384]={};
    size_t used=0;
    void add(const char *fmt,...) {
        if(used>=sizeof(data))return;
        va_list args;va_start(args,fmt);
        int k=vsnprintf(data+used,sizeof(data)-used,fmt,args);va_end(args);
        if(k<0 || size_t(k)>=sizeof(data)-used) used=sizeof(data);
        else used+=size_t(k);
    }
    void num(float x) {if(isfinite(x))add("%.1f",double(roundf(x*10.f)/10.f));else add("null");}
    void stringValue(const char *s) {
        add("\"");
        while(*s) {
            unsigned char ch=(unsigned char)*s++;
            if(ch=='"'||ch=='\\')add("\\%c",ch);
            else if(ch>=32 && ch<=126)add("%c",ch);
            else add(" ");
        }
        add("\"");
    }
    void rating(const char* k, guide::Rating r) {
        add("\"%s\":[%d,",k,r.color);stringValue(r.word);add("]");
    }
    void outside(const outdoors::Snapshot &o) {
        add(",\"outdoor\":{\"enabled\":%s,\"mode\":\"%s\",\"place\":",o.enabled?"true":"false",o.automatic?"IP":"Manual");
        stringValue(o.place);
        add(",\"temperature\":");num(o.hasTemp()?o.temp:NAN);
        add(",\"temperature_age_min\":%d,\"us_aqi\":",o.age(o.weatherTime));
        if(o.hasAir())add("%d",o.us);else add("null");
        add(",\"aqi_age_min\":%d,\"source\":",o.age(o.airTime));stringValue(o.source());
        add(",\"station\":");stringValue(o.station);add(",\"agency\":");stringValue(o.agency);
        add(",\"km\":");num(o.km);
        add(",\"note\":");stringValue(o.details);
        add(",\"india_aqi\":");
        if(o.hasIndia())add("%d",o.india);else add("null");
        add(",\"india_age_min\":%d,\"india_partial\":%s,\"india_source\":",o.age(o.indiaTime),o.indiaPartial?"true":"false");
        stringValue(o.scaleSource(false));
        add(",\"india_station\":");stringValue(o.indiaStation);add(",\"india_agency\":");stringValue(o.indiaAgency);add(",\"india_km\":");num(o.indiaKm);add(",\"india_note\":");stringValue(o.indiaNote);
        add(",\"weather_note\":");stringValue(o.weatherNote);
        add(",\"clock\":%s,",o.now>0?"true":"false");
        rating("tempGrade",o.tempGrade());add(",");rating("airGrade",o.airGrade());add(",");rating("indiaGrade",o.scaleGrade(false));add("}");
    }
    bool generate(const Model &model,Time now,const outdoors::Snapshot &out=outdoors::Snapshot{},const deviceprefs::Config *pref=nullptr,bool usa=true) {
        used=0;
        const View v=model.view(now);
        add("{\"state\":\"%s\",\"current\":%s,\"age_ms\":",v.state,v.current?"true":"false");
        if(model.valid)add("%llu",(unsigned long long)(now-model.last));else add("null");
        add(",\"flags\":%lu,\"samples\":%u,\"aqi\":",(unsigned long)model.flags,v.samples);
        const int shown=usa?room::usPair(v.fine,v.coarse):v.index;
        auto g=usa?guide::outsideAQI(shown):guide::indiaAQI(shown);
        if(shown<0)add("null");else add("%d",shown);
        int fine=usa?usSubIndex(v.fine,true):subIndex(v.fine,true);
        int coarse=usa?usSubIndex(v.coarse,false):subIndex(v.coarse,false);
        add(",\"category\":");stringValue(g.word);
        add(",\"mood\":\"%s\",\"band\":%d,\"leads\":\"%s\"",
            expression(shown),g.color,shown<0?"":fine>coarse?"PM2.5":coarse>fine?"PM10":"both");
        add(",\"pm25_avg\":");num(v.fine);add(",\"pm10_avg\":");num(v.coarse);
        const char *keys[]={"pm1","pm25","pm4","pm10","humidity","temperature","voc","nox","co2"};
        for(int i=0;i<FIELDS;++i) {add(",\"%s\":",keys[i]);num(v.raw[i]);}
        add(R"(,"display_aqi":)");if(shown<0)add("null");else add("%d",shown);
        add(R"(,"display_category":)");stringValue(g.word);
        add(R"(,"display_band":%d,"display_scale":"%s","temperature_unit":"%s","firmware_version":)",g.color,usa?"US":"India",pref&&pref->fahrenheit?"F":"C");stringValue(deviceprefs::version);
        add(R"(,"device_name":)");stringValue(pref?pref->name:"Daud Air Monitor");
        add(",\"ratings\":{");
        for(int i=0;i<FIELDS;i++) {
            if(i)add(",");
            rating(keys[i],guide::reading(v.raw,i,usa));
        }
        add(",");rating("pm25_avg",usa?guide::usParticles(v.fine,true):guide::pm(v.fine,true));add(",");
        rating("pm10_avg",usa?guide::usParticles(v.coarse,false):guide::pm(v.coarse,false));add("}");
        const bool enabled=out.enabled&&(pref?pref->location.api.active():true);
        add(R"(,"outdoor_configured":%s,"outdoor_scale":"%s")",enabled?"true":"false",(pref?pref->location.api.outdoorUS(usa):usa)?"US":"India");
        if(enabled)outside(out);else outside(outdoors::Snapshot{});
        add(",\"history_minutes\":1440,\"history_bin_minutes\":5,\"history\":[");
        for(int k=0;k<3;k++) {
            add(k?",[":"[");
            for(int j=0;j<History::graphPoints;j++) {if(j)add(",");num(model.history.graphAt(now,j,k));}
            add("]");
        }
        add("]}");
        return used<sizeof data;
    }
};
}
