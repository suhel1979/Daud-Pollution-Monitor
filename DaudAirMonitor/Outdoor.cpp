// Single background worker. No callbacks run on the display, sensor or HTTP loop.
// Network replies live in PSRAM. Only a bounded, sanitized summary leaves the worker.
#include <Arduino.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <new>
#include "OutdoorParser.h"

namespace outdoors {
namespace pref=outsideSettings;
static QueueHandle_t mailbox=nullptr,commands=nullptr,jobs=nullptr,catalogs=nullptr;
static bool started=false;
static Command latest;
static bool haveConfig=false;
void configure(const deviceprefs::Location &cfg,uint32_t revision){
    latest.config=cfg;latest.revision=revision;haveConfig=true;
    if(commands)xQueueOverwrite(commands,&latest);
}
bool ask(const Job &job){if(!jobs||!started||WiFi.status()!=WL_CONNECTED)return false;Job copy=job;return xQueueOverwrite(jobs,&copy)==pdPASS;}
bool pollCatalog(Catalog &out){return catalogs&&xQueueReceive(catalogs,&out,0)==pdTRUE;}
static room::Time due=0, retry=0;
static bool prevOnline=false;
#if defined(CONFIG_MBEDTLS_CERTIFICATE_BUNDLE) && CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
static esp_err_t onEvent(esp_http_client_event_t *ev) {
    if(ev->event_id==HTTP_EVENT_ON_DATA && ev->data_len>0) {
        auto *doc=static_cast<Document*>(ev->user_data);
        doc->append(static_cast<const char*>(ev->data),size_t(ev->data_len));
    }
    return ESP_OK;
}
#endif
static bool get(Document &doc,const char *url,const char *service,char *why=nullptr,size_t cap=0) {
    auto note=[&](const char *msg){if(why&&cap)snprintf(why,cap,"%s",msg);};
    note("");
    doc.reset();
    if(WiFi.status()!=WL_CONNECTED){note("Home Wi-Fi not connected.");return false;}
#if defined(CONFIG_MBEDTLS_CERTIFICATE_BUNDLE) && CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
    esp_http_client_config_t cfg{};
    cfg.url=url;
    cfg.user_data=&doc;
    cfg.event_handler=onEvent;
    cfg.crt_bundle_attach=esp_crt_bundle_attach;
    cfg.timeout_ms=8000;
    cfg.disable_auto_redirect=true;
    cfg.buffer_size=2048;
    cfg.buffer_size_tx=1024;
    esp_http_client_handle_t client=esp_http_client_init(&cfg);
    if(!client){note("HTTPS client unavailable.");return false;}
    esp_http_client_set_header(client,"Accept","application/json");
    esp_http_client_set_header(client,"Accept-Encoding","identity");
    esp_err_t result=esp_http_client_perform(client);
    int status=esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    bool ok=result==ESP_OK && status==200 && doc.parse();
    if(!ok){
        if(status==401||status==403)note("API key rejected (HTTP 401/403).");
        else if(status==400)note("Request rejected (HTTP 400). Check key/access.");
        else if(status==429)note("Provider rate limit (HTTP 429). Try later.");
        else if(status>=500)note("Provider temporarily unavailable (HTTP 5xx).");
        else if(result!=ESP_OK)note("HTTPS connection failed. Check Wi-Fi/time.");
        else if(status!=200)note("Unexpected provider HTTP response.");
        else note("Provider response invalid or too large.");
    }
    if(!ok) Serial.printf("Outdoor %s unavailable (HTTP %d, %s).\n",service,status,esp_err_to_name(result));
    return ok;
#else
    (void)url;(void)service;
    note("HTTPS certificate bundle unavailable.");
    Serial.println("Outdoor HTTPS requires the ESP32 root certificate bundle.");
    return false;
#endif
}

static bool encode(char *dst,size_t cap,const char *src) {
    static const char hex[]="0123456789ABCDEF";
    size_t j=0;
    for(unsigned char c; (c=(unsigned char)*src++);) {
        bool plain=(c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.';
        if(plain){if(j+1>=cap)return false; dst[j++]=char(c);}
        else {if(j+3>=cap)return false; dst[j++]='%'; dst[j++]=hex[c>>4]; dst[j++]=hex[c&15];}
    }
    if(j>=cap)return false;
    dst[j]=0;return true;
}
// A page of 60 keeps even the wider data.gov.in schema within the JSON buffer.
static bool listCpcb(Document &doc,const Position &pos,Snapshot &s,const char *city,const char *key,
                     Document::Pick &pick,Catalog *catalog,const char *selected,char *why,size_t cap) {
    char enc[288],url[768];
    if(!encode(enc,sizeof enc,city)){snprintf(why,cap,"Choose a city in Location & stations.");return false;}
    if(s.now<1577836800){snprintf(why,cap,"Waiting for network time.");return false;}
    int total=0;
    for(const char *pollutant:{"PM2.5","PM10"}){
        for(int page=0;page<4;++page){
            snprintf(url,sizeof url,
                "https://api.data.gov.in/resource/%s?api-key=%s&format=json&offset=%d&limit=60&filters[city]=%s&filters[pollutant_id]=%s",
                pref::CPCB_RESOURCE,key,page*60,enc,pollutant);
            bool ok=get(doc,url,"CPCB",why,cap);
            memset(url,0,sizeof url);
            if(!ok){if(pick.ok||(catalog&&catalog->count))return true;return false;}
            if(!doc.cpcbRows()){snprintf(why,cap,"CPCB request rejected. Check key/API access.");return pick.ok||(catalog&&catalog->count);}
            int count=doc.cpcbCount();total+=count;
            if(catalog)doc.cpcbCatalog(*catalog,pos,s,city);
            else doc.nearestStation(pick,pos,s,selected,city);
            if(count<60)break;
        }
        if(pick.ok||(catalog&&catalog->count))return true;
    }
    snprintf(why,cap,"%s",total?"No recent valid CPCB PM readings nearby.":"No CPCB rows for this city. Check location.");
    return false;
}
static bool fetchCpcb(Document &doc,const Position &pos,Snapshot &s,const char *city,const char *key,const char *selected,char *why,size_t cap) {
    Document::Pick pick;
    if(!listCpcb(doc,pos,s,city,key,pick,nullptr,selected,why,cap))return false;
    char enc[288],url[768];
    if(!encode(enc,sizeof enc,pick.name))return false;
    snprintf(url,sizeof url,
        "https://api.data.gov.in/resource/%s?api-key=%s&format=json&offset=0&limit=40&filters[station]=%s",
        pref::CPCB_RESOURCE,key,enc);
    bool full=get(doc,url,"CPCB station",why,cap)&&doc.applyStation(s,pick);
    memset(url,0,sizeof url);
    if(full)return true;
    bool partial=true;
    int idx=room::cpcbCombine(pick.pm25,pick.pm10,NAN,NAN,NAN,NAN,NAN,partial);
    int64_t measured=indiaStamp(pick.stamp);
    if(idx<0||!s.fresh(measured,180))return false;
    s.india=idx;s.indiaTime=measured;s.indiaFeed=Feed::Station;
    s.indiaKm=pick.km;s.indiaPartial=true;
    snprintf(s.indiaStation,sizeof s.indiaStation,"%s",pick.name);
    snprintf(s.indiaAgency,sizeof s.indiaAgency,"Central Pollution Control Board");
    return true;
}
static bool tryIndia(Document &doc,const Position &pos,Snapshot &s,const char *key,const char *selected,char *why,size_t cap) {
    char first[40],second[40];
    bool have=cpcbCity(pos.place,first,sizeof first);
    snprintf(why,cap,"Choose an Indian city in Location & stations.");
    if(have&&fetchCpcb(doc,pos,s,first,key,selected,why,cap))return true;
    // Do not repeat requests with rejected credentials, rate-limits or connection errors.
    if(have&&strncmp(why,"No ",3))return false;
    if(cpcbCity(pos.region,second,sizeof second)&&(!have||strcmp(first,second)))
        return fetchCpcb(doc,pos,s,second,key,selected,why,cap);
    return false;
}

static void sendSnapshot(Snapshot &s) {
    s.now=time(nullptr);
    xQueueOverwrite(mailbox,&s);
}
static bool locate(Document &doc,Position &pos,Snapshot &s,int64_t &locateAt,const Command &cmd){
    const auto &cfg=cmd.config;
    s.automatic=cfg.automatic;s.revision=cmd.revision;
    s.now=time(nullptr);
    if(!cfg.automatic){
        pos.lat=cfg.lat;pos.lon=cfg.lon;pos.valid=true;
        snprintf(pos.place,sizeof pos.place,"%s",cfg.city);snprintf(pos.region,sizeof pos.region,"%s",cfg.region);
        snprintf(pos.country,sizeof pos.country,"%s",cfg.country);
    } else if(!pos.valid || s.now>=locateAt) {
        Position next;
        if(!get(doc,"https://ipwho.is/?fields=success,latitude,longitude,city,region,country","location")||!doc.location(next)){
            if(!pos.valid || s.now>=locateAt+6*3600){
                pos=Position{};s=Snapshot{};
                snprintf(s.details,sizeof s.details,"IP location unavailable. Retrying.");
                snprintf(s.indiaNote,sizeof s.indiaNote,"IP location unavailable. Choose city manually.");
                s.revision=cmd.revision;s.automatic=cfg.automatic;sendSnapshot(s);return false;
            }
        }else{
            if(pos.valid && (distanceKm(next.lat,next.lon,pos.lat,pos.lon)>1 || strcmp(next.place,pos.place)))
                s=Snapshot{};
            pos=next;locateAt=s.now+6*3600;
        }
    }
    s.revision=cmd.revision;s.automatic=cfg.automatic;
    snprintf(s.place,sizeof s.place,"%s",pos.place);
    return pos.valid;
}
static void refresh(Document &doc,Position &pos,Snapshot &s,int64_t &locateAt,const Command &cmd) {
    const auto &cfg=cmd.config;const auto &keys=cfg.api;
    if(!keys.active()){s=Snapshot{};s.enabled=false;s.revision=cmd.revision;sendSnapshot(s);return;}
    if(!locate(doc,pos,s,locateAt,cmd))return;
    s.enabled=true;
    s.details[0]=0;
    sendSnapshot(s);
    char url[768];
    snprintf(url,sizeof url,"https://api.open-meteo.com/v1/forecast?latitude=%.3f&longitude=%.3f&current=temperature_2m&temperature_unit=celsius&timeformat=unixtime",pos.lat,pos.lon);
    if(!get(doc,url,"weather")||!doc.model(s,true))
        snprintf(s.weatherNote,sizeof s.weatherNote,"Weather refresh failed");
    sendSnapshot(s);
    bool usFound=false;
    if(cfg.source!=deviceprefs::Source::Model&&keys.hasWaqi()){
        if(cfg.source==deviceprefs::Source::Station&&cfg.provider==deviceprefs::Provider::US)
            snprintf(url,sizeof url,"https://api.waqi.info/feed/@%lu/?token=%s",(unsigned long)cfg.uid,keys.waqi);
        else snprintf(url,sizeof url,"https://api.waqi.info/feed/geo:%.3f;%.3f/?token=%s",pos.lat,pos.lon,keys.waqi);
        usFound=get(doc,url,"station") && doc.station(s,pos);
        memset(url,0,sizeof url);
    }
    bool indiaFound=false;
    char indiaWhy[72];
    indiaWhy[0]=0;
    if(cfg.source==deviceprefs::Source::Model)snprintf(indiaWhy,sizeof indiaWhy,"Modeled air quality selected.");
    else if(keys.hasCpcb()) {
        indiaFound=tryIndia(doc,pos,s,keys.cpcb,cfg.source==deviceprefs::Source::Station&&cfg.provider==deviceprefs::Provider::India?cfg.station:nullptr,indiaWhy,sizeof indiaWhy);
    } else snprintf(indiaWhy,sizeof indiaWhy,"Add a data.gov.in key for a CPCB station.");
    if(!usFound)snprintf(s.details,sizeof s.details,"%s",keys.hasWaqi()?"No fresh WAQI station. Check key or location.":"WAQI key not configured.");
    if(!indiaFound){
        s.india=-1;s.indiaTime=0;s.indiaFeed=Feed::None;s.indiaStation[0]=s.indiaAgency[0]=0;s.indiaKm=NAN;
        snprintf(s.indiaNote,sizeof s.indiaNote,"%s",indiaWhy);
    }
    if(keys.model&&((!usFound&&keys.usAllowed())||(!indiaFound&&keys.indiaAllowed()))) {
        snprintf(url,sizeof url,
            "https://air-quality-api.open-meteo.com/v1/air-quality?latitude=%.3f&longitude=%.3f&current=us_aqi,pm2_5,pm10,nitrogen_dioxide,ozone,sulphur_dioxide,carbon_monoxide&timeformat=unixtime",
            pos.lat,pos.lon);
        bool model=get(doc,url,"air model");
        if(!usFound&&keys.usAllowed()) {
            const char *info=!keys.waqi[0]?"No station token":!keys.hasWaqi()?"Check station token":"Nearby station unavailable";
            if(model && doc.model(s,false))
                snprintf(s.details,sizeof s.details,"%s",keys.waqi[0]?
                    (keys.hasWaqi()?"No recent station in range. Using model.":"Check the WAQI token in Outdoor Data > API Keys."):
                    "Add a WAQI token for nearby station readings.");
            else
                snprintf(s.details,sizeof s.details,"%s. AQI refresh failed.",info);
        }
        if(!indiaFound&&keys.indiaAllowed()) {
            if(model && doc.modelIndia(s)) {
                if(!keys.hasCpcb())snprintf(s.indiaNote,sizeof s.indiaNote,"Open-Meteo modeled estimate.");
                // Preserve a CPCB-specific failure reason even when the model succeeds.
            }else if(!s.hasIndia()&&!s.indiaNote[0])snprintf(s.indiaNote,sizeof s.indiaNote,"Indian AQI refresh failed.");
        }
    }
    if(!usFound&&s.feed==Feed::Model && cfg.source==deviceprefs::Source::Model)snprintf(s.details,sizeof s.details,"Modeled air quality selected.");
    if(!usFound&&cfg.source==deviceprefs::Source::Station&&cfg.provider==deviceprefs::Provider::US)
        snprintf(s.details,sizeof s.details,keys.model?"Selected station unavailable. Model allowed.":"Selected station unavailable.");
    if(indiaFound) s.indiaNote[0]=0;
    sendSnapshot(s);
    Serial.printf("Outside | weather %s, US %s, India %s\n",
        s.hasTemp()?"ready":"unavailable",
        s.hasUs()?s.source():"unavailable",
        s.hasIndia()?s.scaleSource(false):"unavailable");
}

static void runJob(Document &doc,const Job &job,Position &pos,Snapshot &s,int64_t &locateAt,const Command &cmd){
    Catalog result;result.serial=job.serial;result.kind=job.kind;
    const auto &keys=cmd.config.api;
    char url[768],enc[300];
    bool ok=false;
    if(job.kind==Query::Geocode){
        // Open-Meteo expects a place name separately from the optional ISO country code.
        // A full country name is also accepted, by filtering returned country names.
        char place[100];snprintf(place,sizeof place,"%s",job.query);
        char *qual=strrchr(place,',');const char *filter="";
        if(qual){*qual++=0;while(*qual==' ')++qual;size_t n=strlen(qual);while(n&&qual[n-1]==' ')qual[--n]=0;filter=qual;}
        size_t n=strlen(place);while(n&&place[n-1]==' ')place[--n]=0;
        const char *name=place;while(*name==' ')++name;
        const char *code="";
        struct Country{const char *name,*code;};
        static const Country common[]={{"India","IN"},{"United States","US"},{"USA","US"},{"United Kingdom","GB"},{"UK","GB"},{"Canada","CA"},{"Australia","AU"},{"United Arab Emirates","AE"},{"UAE","AE"},{"Pakistan","PK"},{"Sri Lanka","LK"},{"Bangladesh","BD"},{"Nepal","NP"},{"Maldives","MV"},{"Singapore","SG"},{"Germany","DE"},{"France","FR"},{"Japan","JP"},{"China","CN"},{"Oman","OM"}};
        for(const auto &entry:common)if(sameText(filter,entry.name)){code=entry.code;break;}
        char iso[3]={};
        if(!code[0]&&strlen(filter)==2&&((filter[0]>='A'&&filter[0]<='Z')||(filter[0]>='a'&&filter[0]<='z'))&&((filter[1]>='A'&&filter[1]<='Z')||(filter[1]>='a'&&filter[1]<='z'))){
            for(int i=0;i<2;i++)iso[i]=filter[i]>='a'?char(filter[i]-32):filter[i];code=iso;
        }
        if(strlen(name)>=2&&encode(enc,sizeof enc,name)){
            snprintf(url,sizeof url,"https://geocoding-api.open-meteo.com/v1/search?name=%s&count=%d&language=en&format=json%s%s",enc,filter[0]&&!code[0]?40:6,code[0]?"&countryCode=":"",code);
            ok=get(doc,url,"city search")&&doc.geocode(result,code[0]?"":filter);
        }
    }else if(locate(doc,pos,s,locateAt,cmd)){
        s.enabled=keys.active();
        if(job.kind==Query::IndiaStations&&keys.hasCpcb()){
            char city[40],last[40]{};
            for(const char *name:{pos.place,pos.region}){
                if(!cpcbCity(name,city,sizeof city)||!strcmp(city,last))continue;
                snprintf(last,sizeof last,"%s",city);
                Document::Pick unused;
                if(listCpcb(doc,pos,s,city,keys.cpcb,unused,&result,nullptr,result.message,sizeof result.message)){ok=true;break;}
                if(strncmp(result.message,"No ",3))break;
            }
        }else if(job.kind==Query::USStations&&keys.hasWaqi()){
            // Bound reply size and candidate radius. The station feed is
            // subsequently validated for freshness and distance independently.
            double la=pos.lat,lo=pos.lon,dy=.16,dx=.16/fmax(.3,cos(la*.01745329252));
            snprintf(url,sizeof url,"https://api.waqi.info/map/bounds/?latlng=%.4f,%.4f,%.4f,%.4f&token=%s",
                fmax(-90.,la-dy),fmax(-180.,lo-dx),fmin(90.,la+dy),fmin(180.,lo+dx),keys.waqi);
            ok=get(doc,url,"WAQI stations")&&doc.waqiCatalog(result,pos);
        }
    }
    memset(url,0,sizeof url);
    if(ok||!result.message[0])snprintf(result.message,sizeof result.message,"%s",ok?"Select a result":
        job.kind==Query::Geocode?"No matches. Check spelling, country and Wi-Fi.":
        job.kind==Query::IndiaStations&&!keys.hasCpcb()?"CPCB API key required in Outdoor Data > API Keys.":
        job.kind==Query::USStations&&!keys.hasWaqi()?"WAQI token required in Outdoor Data > API Keys.":"No nearby station results. Try nearest or model.");
    xQueueOverwrite(catalogs,&result);
}
static void worker(void *) {
    Position pos;Snapshot s;Command cmd;
    int64_t locateAt=0,nextAt=0;
    while(true){
        Command change;
        if(xQueueReceive(commands,&change,0)==pdTRUE){
            cmd=change;pos=Position{};s=Snapshot{};s.automatic=cmd.config.automatic;s.revision=cmd.revision;s.enabled=cmd.config.api.active();locateAt=0;nextAt=0;
        }
        const int64_t now=time(nullptr);
        if(WiFi.status()==WL_CONNECTED&&now>=1704067200){
            Job job;const bool queried=xQueueReceive(jobs,&job,0)==pdTRUE;
            if(queried||(cmd.config.api.active()&&now>=nextAt)){
                void *ptr=heap_caps_malloc(sizeof(Document),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
                if(ptr){
                    Document *doc=new(ptr) Document;
                    if(queried)runJob(*doc,job,pos,s,locateAt,cmd);
                    else {refresh(*doc,pos,s,locateAt,cmd);nextAt=time(nullptr)+int(cmd.config.refresh)*60;}
                    doc->~Document();heap_caps_free(ptr);
                }else{
                    if(queried){Catalog cat;cat.serial=job.serial;cat.kind=job.kind;snprintf(cat.message,sizeof cat.message,"Outdoor memory unavailable.");xQueueOverwrite(catalogs,&cat);}
                    else {snprintf(s.details,sizeof s.details,"Check OPI PSRAM for outdoor data.");sendSnapshot(s);nextAt=now+60;}
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(350));
    }
}
void begin(){
    if(!pref::ENABLED||mailbox)return;
    mailbox=xQueueCreate(1,sizeof(Snapshot));commands=xQueueCreate(1,sizeof(Command));
    jobs=xQueueCreate(1,sizeof(Job));catalogs=xQueueCreate(1,sizeof(Catalog));
    if(!haveConfig){latest.config.automatic=pref::USE_IP_LOCATION;latest.config.lat=pref::LATITUDE;
        latest.config.lon=pref::LONGITUDE;latest.config.refresh=pref::REFRESH_MINUTES;
        snprintf(latest.config.city,sizeof latest.config.city,"%s",pref::PLACE);}
    if(commands)xQueueOverwrite(commands,&latest);
}
bool tick(Snapshot &out,room::Time now,bool online) {
    if(!pref::ENABLED)return false;
    bool changed=false;
    if(!mailbox||!commands||!jobs||!catalogs){
        if(!out.details[0])snprintf(out.details,sizeof out.details,"Outdoor memory unavailable");
        return false;
    }
    if(online && !prevOnline) {
        due=now+8000;
        if(!started)configTime(0,0,"time.cloudflare.com","pool.ntp.org","time.google.com");
    }
    prevOnline=online;
    if(online && !started && now>=due && now>=retry) {
        retry=now+60000;
        started=xTaskCreate(worker,"outside",16384,nullptr,1,nullptr)==pdPASS;
        if(!started)snprintf(out.details,sizeof out.details,"Outdoor worker unavailable. Retrying.");
        changed=true;
    }
    Snapshot received;
    if(xQueueReceive(mailbox,&received,0)==pdTRUE&&received.revision==latest.revision){out=received;changed=true;}
    int64_t epoch=time(nullptr);
    out.now=epoch>=1704067200?epoch:0;
    return changed;
}
}
