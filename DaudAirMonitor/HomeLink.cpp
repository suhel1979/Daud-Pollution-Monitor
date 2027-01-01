// Arduino-ESP32 4.0.0 on ESP32-S3. The Matter stack lives in this
// translation unit so its headers do not change the LCD or web code.
#include <Arduino.h>
#include <esp_arduino_version.h>
#if ESP_ARDUINO_VERSION_MAJOR < 4
#error "Daud Air Monitor needs esp32 by Espressif Systems 4.0.0 in Boards Manager."
#endif
#include <Matter.h>
#include <esp_random.h>
#include <mdns.h>
#include <app/clusters/air-quality-server/AirQualityCluster.h>
#include <app/clusters/temperature-measurement-server/TemperatureMeasurementCluster.h>
#include <app/clusters/relative-humidity-measurement-server/RelativeHumidityMeasurementCluster.h>
#include <app/data-model/Nullable.h>
#include <app/server/CommissioningWindowManager.h>
#include <app/server/Server.h>
#include <platform/CommissionableDataProvider.h>
#include <clusters/AirQuality/Enums.h>
#include <clusters/AirQuality/ClusterId.h>
#include <clusters/TemperatureMeasurement/ClusterId.h>
#include <clusters/RelativeHumidityMeasurement/ClusterId.h>
#include <clusters/Pm25ConcentrationMeasurement/Enums.h>
#include <clusters/Pm25ConcentrationMeasurement/ClusterId.h>
#include <clusters/Pm10ConcentrationMeasurement/ClusterId.h>
#include <clusters/CarbonDioxideConcentrationMeasurement/ClusterId.h>
#include <atomic>
#include "HomeLink.h"

namespace roomhome {
namespace ep = esp_matter::endpoint;
namespace cl = esp_matter::cluster;
namespace ca = chip::app::Clusters;
namespace dm = chip::app::DataModel;
using esp_matter::lock::ScopedChipStackLock;
static std::atomic<bool> identify{false};
static bool running=false, requested=false, serialRequest=false;
static room::Time pollAt=0, updateAt=0, waitingSince=0;
static bool lastUp=false;

class SensorEndPoint final : public MatterEndPoint {
public:
    bool attributeChangeCB(uint16_t, uint32_t, uint32_t, esp_matter_attr_val_t *) override {
        return true;
    }
    bool attach(esp_matter::endpoint_t *p) {
        if(!p || !registerCreatedEndpoint(p)) return false;
        onIdentify([](bool active) {identify.store(active);return true;});
        return true;
    }
    template<class ServerType> ServerType *server(uint32_t id) {
        return static_cast<ServerType*>(findRegisteredCluster(id));
    }
};
static SensorEndPoint particles, temperature, humidity;

// The legacy data-model namespace is used in the stock 4.0.0 ESP32-S3 build.
// Air quality, temperature and humidity are separate from the optional numbers.
#if !defined(CONFIG_ESP_MATTER_ENABLE_GENERATED_DATA_MODEL)
using Units = ca::Pm25ConcentrationMeasurement::MeasurementUnitEnum;
static bool concentration(esp_matter::endpoint_t *p, uint32_t id, Units unit) {
    cl::concentration_measurement::config_t cfg{};
    cfg.measurement_medium=uint8_t(ca::Pm25ConcentrationMeasurement::MeasurementMediumEnum::kAir);
    cfg.feature_flags=cl::concentration_measurement::feature::numeric_measurement::get_id();
    auto &f=cfg.features.numeric_measurement;
    f.measurement_unit=uint8_t(unit);
    f.measured_value=nullptr;
    f.min_measured_value=0.0f;
    f.max_measured_value=nullptr;
    return cl::concentration_measurement::create(p,&cfg,esp_matter::CLUSTER_FLAG_SERVER,id)!=nullptr;
}
static bool setNumber(uint32_t id, float x) {
    nullable<float> n;
    if(isfinite(x) && x>=0) n=x;
    esp_matter_attr_val_t value=esp_matter_nullable_float(n);
    // MeasuredValue is attribute 0 for all three concentration clusters.
    return particles.updateAttributeVal(id,0,&value);
}
#endif

static bool endpoints() {
    if(!Matter.initNode()) return false;
    auto *node=esp_matter::node::get();
    if(!node) return false;
    ep::air_quality_sensor::config_t aq{};
    auto *p=ep::air_quality_sensor::create(node,&aq,esp_matter::ENDPOINT_FLAG_NONE,&particles);
    if(!particles.attach(p)) return false;
    auto *a=cl::get(p,ca::AirQuality::Id);
    namespace f = esp_matter::cluster::air_quality::feature;
    if(!a || f::fair::add(a)!=ESP_OK || f::moderate::add(a)!=ESP_OK ||
            f::very_poor::add(a)!=ESP_OK || f::extremely_poor::add(a)!=ESP_OK) return false;
#if !defined(CONFIG_ESP_MATTER_ENABLE_GENERATED_DATA_MODEL)
    if(!concentration(p,ca::Pm25ConcentrationMeasurement::Id,Units::kUgm3) ||
       !concentration(p,ca::Pm10ConcentrationMeasurement::Id,Units::kUgm3) ||
       !concentration(p,ca::CarbonDioxideConcentrationMeasurement::Id,Units::kPpm)) return false;
#endif
    // Nullable measured values start empty, including on a sensor-less boot.
    ep::temperature_sensor::config_t t{};
    t.temperature_measurement.measured_value=nullptr;
    if(!temperature.attach(ep::temperature_sensor::create(node,&t,esp_matter::ENDPOINT_FLAG_NONE,&temperature)))
        return false;
    ep::humidity_sensor::config_t h{};
    h.relative_humidity_measurement.measured_value=nullptr;
    return humidity.attach(ep::humidity_sensor::create(node,&h,esp_matter::ENDPOINT_FLAG_NONE,&humidity));
}

static bool publish(const room::View &v,bool usa) {
    // Never let a missing sensor masquerade as clean air or as zero degrees.
    dm::Nullable<int16_t> t=dm::NullNullable;
    dm::Nullable<uint16_t> rh=dm::NullNullable;
    const float c=v.raw[room::TEMP], percent=v.raw[room::RH];
    if(v.current && isfinite(c) && c>=-273.15f && c<=327.67f)
        t.SetNonNull(static_cast<int16_t>(lroundf(c*100)));
    if(v.current && isfinite(percent) && percent>=0 && percent<=100)
        rh.SetNonNull(static_cast<uint16_t>(lroundf(percent*100)));
    bool ok=true;
    {
        // Arduino 4.0 uses live CHIP servers for these three readings.
        ScopedChipStackLock guard(portMAX_DELAY);
        auto *a=particles.server<ca::AirQualityCluster>(ca::AirQuality::Id);
        auto *b=temperature.server<ca::TemperatureMeasurementCluster>(ca::TemperatureMeasurement::Id);
        auto *d=humidity.server<ca::RelativeHumidityMeasurementCluster>(ca::RelativeHumidityMeasurement::Id);
        if(!a || a->SetAirQuality(static_cast<ca::AirQuality::AirQualityEnum>(quality(v,usa)))!=
                   chip::Protocols::InteractionModel::Status::Success) ok=false;
        if(!b || b->SetMeasuredValue(t)!=CHIP_NO_ERROR) ok=false;
        if(!d || d->SetMeasuredValue(rh)!=CHIP_NO_ERROR) ok=false;
    }
#if !defined(CONFIG_ESP_MATTER_ENABLE_GENERATED_DATA_MODEL)
    // The optional numeric clusters use the normal attribute store and lock internally.
    if(!setNumber(ca::Pm25ConcentrationMeasurement::Id,v.fine)) ok=false;
    if(!setNumber(ca::Pm10ConcentrationMeasurement::Id,v.coarse)) ok=false;
    if(!setNumber(ca::CarbonDioxideConcentrationMeasurement::Id,v.raw[room::CO2])) ok=false;
#endif
    return ok;
}

static void fail(Panel &s,const char *message) {
    s.hide();s.state=State::Failed;
    Serial.printf("Matter issue: %s. LCD and web monitoring continue.\n",message);
}
void prepare(Panel &s) {
    if(!Matter.selectNetwork(MATTER_NETWORK_WIFI,true)) fail(s,"selectNetwork failed");
}

static void start(Panel &s) {
    // Wi-Fi is active here. Let the Matter library validate the random PIN.
    // No pairing secrets in source, JSON, browser HTML or normal serial logs.
    uint32_t pin=0;
    bool set=false;
    for(unsigned attempt=0;attempt<32 && !set;attempt++) {
        pin=1u+esp_random()%99999998u;
        if(pin!=20202021u) set=Matter.setSetupPasscode(pin);
    }
    if(!set || !Matter.setSetupDiscriminator(uint16_t(esp_random()&0xfffu))) {
        fail(s,"setup code configuration failed");return;
    }
    char serial[20];
    auto id=ESP.getEfuseMac();
    snprintf(serial,sizeof serial,"AR-%012llX",(unsigned long long)id & 0xffffffffffffULL);
    if(!Matter.setDeviceName("Daud Air Monitor") || !Matter.setProductName("Daud Air Monitor") ||
       !Matter.setSerialNumber(serial) || !endpoints()) {
        fail(s,"could not create sensor endpoints");return;
    }
    Matter.begin();
    if(!Matter.isStackStarted()) {fail(s,"stack did not start");return;}
    {
        ScopedChipStackLock guard(portMAX_DELAY);
        auto &mgr=chip::Server::GetInstance().GetCommissioningWindowManager();
        bool paired=Matter.isDeviceCommissioned();
        // Only open a window on an explicit press or serial command.
        if(!paired && mgr.IsCommissioningWindowOpen()) mgr.CloseCommissioningWindow();
        uint32_t activePin=0;
        auto *provider=chip::DeviceLayer::GetCommissionableDataProvider();
        if(!provider || provider->GetSetupPasscode(activePin)!=CHIP_NO_ERROR || activePin!=pin) {
            fail(s,"private setup code unavailable");return;
        }
        s.state=paired ? State::Paired : State::Standby;
    }
    running=true;
    Serial.println(s.state==State::Paired ? "Matter paired." :
        "Matter ready. Tap Connect > Apple Home or send 5 for a private code.");
}
void request(Panel &s,bool serial) {
    if(s.state==State::Failed) {
        if(serial) Serial.println("Matter did not start. Check the startup log.");
        return;
    }
    requested=true;serialRequest=serial;pollAt=0;
}

static void pairing(Panel &s) {
    bool paired,open,busy;
    {
        ScopedChipStackLock guard(portMAX_DELAY);
        auto &server=chip::Server::GetInstance();
        auto &mgr=server.GetCommissioningWindowManager();
        paired=Matter.isDeviceCommissioned();
        busy=!server.GetFailSafeContext().IsFailSafeFullyDisarmed();
        if(requested && !paired && !busy && !mgr.IsCommissioningWindowOpen()) {
            const auto err=mgr.OpenBasicCommissioningWindow(chip::System::Clock::Seconds32(300),
                                chip::CommissioningWindowAdvertisement::kDnssdOnly);
            if(err!=CHIP_NO_ERROR) Serial.println("Matter pairing window failed. Check Wi-Fi and try again.");
        }
        open=mgr.IsCommissioningWindowOpen();
    }
    State prev=s.state;
    s.state=busy ? State::Busy : paired ? State::Paired : open ? State::Open : State::Standby;
    if(s.state!=State::Open) s.hide();
    else if(!s.digits[0]) {
        const String manual=Matter.getManualPairingCode();
        if(manual.length()==11 && strspn(manual.c_str(),"0123456789")==11)
            memcpy(s.digits,manual.c_str(),12);
        s.makeQR(Matter.getOnboardingQRCodeUrl().c_str());
    }
    if(s.state==State::Paired && prev!=State::Paired) Serial.println("Matter paired.");
    if(serialRequest) {
        if(s.state==State::Paired) Serial.println("Matter already paired.");
        else if(s.state==State::Open && s.digits[0])
            Serial.printf("Private Matter code: %s  (do not share)\n",s.digits);
        else Serial.println("Pairing code unavailable. Wait a moment, then send 5 again.");
    }
    requested=serialRequest=false;
}

bool tick(Panel &s,const room::Model &model,room::Time now,bool connected,bool usa) {
    if(s.state==State::Failed) return false;
    if(!connected) {
        bool change=lastUp;
        if(lastUp) {s.hide();s.state=State::Waiting;s.ipv6Missing=false;}
        lastUp=false;waitingSince=0;requested=serialRequest=false;return change;
    }
    if(!lastUp) {waitingSince=now;pollAt=0;updateAt=0;lastUp=true;}
    if(now<pollAt) return false;
    pollAt=now+500;
    const State old=s.state;
    const bool wasMissing=s.ipv6Missing, oldIdentify=s.identifying, oldError=s.dataError;
    if(!running) {
        // Zero timeout only checks for a local IPv6 address. Never block the sensor loop.
        if(!Matter.waitForNetwork(0)) {
            s.ipv6Missing=(now-waitingSince>=10000);
            if(serialRequest && s.ipv6Missing) {
                Serial.println("Matter waiting for local IPv6. Check your LAN, then send 5.");
                serialRequest=requested=false;
            }
            return wasMissing!=s.ipv6Missing;
        }
        s.ipv6Missing=false;
        start(s);
        if(!running) return true;
    }
    s.identifying=identify.load();
    pairing(s);
    if(now>=updateAt) {
        updateAt=now+2500;
        s.dataError=!publish(model.view(now),usa);
        if(s.dataError && !oldError) Serial.println("Matter sensor update failed. Check the device log.");
        if(!s.dataError && oldError) Serial.println("Matter sensor updates recovered.");
    }
    return s.state!=old || oldIdentify!=s.identifying || oldError!=s.dataError || wasMissing!=s.ipv6Missing;
}

// Explicit local confirmation only. The core decommissions the existing
// Matter fabric and restarts; normal Wi-Fi toggles never erase pairing.
void repair(Panel &panel) {
    if(!running)return;
    panel.hide(); Matter.decommission();
}

// Matter owns the primary mDNS hostname. Register an IPv4 alias for the
// dashboard without resetting Matter discovery during a Wi-Fi reconnect.
bool addLocalName(uint32_t ip) {
    if(!running) return false;
    mdns_ip_addr_t addr{};
    addr.addr.type=ESP_IPADDR_TYPE_V4;
    addr.addr.u_addr.ip4.addr=ip;
    return mdns_delegate_hostname_add(settings::HOST,&addr)==ESP_OK;
}
void removeLocalName() {
    if(running) mdns_delegate_hostname_remove(settings::HOST);
}
}
