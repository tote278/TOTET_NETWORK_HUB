#include "local_ble.h"
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLESecurity.h>
#include <atomic>

namespace {
constexpr char Service[]="3c1dcc00-7e7b-4605-a8b3-f26c1ba4ec00";
constexpr char Control[]="3c1dcc01-7e7b-4605-a8b3-f26c1ba4ec00";
constexpr char Telemetry[]="3c1dcc02-7e7b-4605-a8b3-f26c1ba4ec00";
constexpr int Disconnected=-1;
std::atomic<bool> active{false};
std::atomic<uint32_t> pairingPin{0};
std::atomic<int> connection{Disconnected};
BLEServer *server;
BleCommandSink commandSink;
uint8_t telemetry[IOT_SAMPLE_BYTES];
portMUX_TYPE reportLock=portMUX_INITIALIZER_UNLOCKED;

class Access final : public BLESecurityCallbacks {
    uint32_t onPassKeyRequest() override { return pairingPin.load(); }
    void onPassKeyNotify(uint32_t) override {}
    bool onConfirmPIN(uint32_t) override { return false; }
    bool onSecurityRequest() override { return active.load(); }
    void onAuthenticationComplete(esp_ble_auth_cmpl_t result) override
    {
        if (!result.success || !active.load()) esp_ble_gap_disconnect(result.bd_addr);
    }
};

class Connection final : public BLEServerCallbacks {
    void onConnect(BLEServer *peer,esp_ble_gatts_cb_param_t *event) override
    {
        int prior=Disconnected;
        const int id=event->connect.conn_id;
        if (!active.load() || !connection.compare_exchange_strong(prior,id)) peer->disconnect(id);
    }

    void onDisconnect(BLEServer *,esp_ble_gatts_cb_param_t *event) override
    {
        int prior=event->disconnect.conn_id;
        if (connection.compare_exchange_strong(prior,Disconnected) && active.load()) BLEDevice::startAdvertising();
    }
};

class Commands final : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *characteristic,esp_ble_gatts_cb_param_t *event) override
    {
        if (event->write.is_prep || !active.load() || event->write.conn_id!=connection.load()) return;
        constexpr uint32_t MinimumIntervalMs=75;
        const uint32_t now=millis();
        if (now-lastCommand<MinimumIntervalMs) return;
        const auto input=characteristic->getValue();
        LocalCommand parsed;
        if (localCommandParse(input.data(),input.size(),parsed) && commandSink(parsed)) lastCommand=now;
    }
    uint32_t lastCommand=0;
};

class Reports final : public BLECharacteristicCallbacks {
    void onRead(BLECharacteristic *characteristic,esp_ble_gatts_cb_param_t *) override
    {
        uint8_t copy[sizeof(telemetry)]={};
        if (active.load()) {
            portENTER_CRITICAL(&reportLock);
            memcpy(copy,telemetry,sizeof(copy));
            portEXIT_CRITICAL(&reportLock);
        }
        characteristic->setValue(copy,sizeof(copy));
    }
};

Access access;
Connection callbacks;
Commands commands;
Reports reports;

bool configure()
{
    BLEDevice::init("TOTET-LOCAL");
    if (!BLEDevice::getInitialized()) return false;
    BLEDevice::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT_MITM);
    BLEDevice::setSecurityCallbacks(&access);
    uint8_t strict=ESP_BLE_ONLY_ACCEPT_SPECIFIED_AUTH_ENABLE;
    uint8_t auth=ESP_LE_AUTH_REQ_SC_MITM;
    uint8_t outputOnly=ESP_IO_CAP_OUT;
    if (esp_ble_gap_set_security_param(ESP_BLE_SM_ONLY_ACCEPT_SPECIFIED_SEC_AUTH,&strict,1)!=ESP_OK ||
        esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE,&auth,1)!=ESP_OK ||
        esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE,&outputOnly,1)!=ESP_OK) return false;
    server=BLEDevice::createServer();
    server->setCallbacks(&callbacks);
    auto *service=server->createService(Service);
    auto *control=service->createCharacteristic(Control,BLECharacteristic::PROPERTY_WRITE);
    control->setAccessPermissions(ESP_GATT_PERM_WRITE_ENC_MITM);
    control->setCallbacks(&commands);
    auto *status=service->createCharacteristic(Telemetry,BLECharacteristic::PROPERTY_READ);
    status->setAccessPermissions(ESP_GATT_PERM_READ_ENC_MITM);
    status->setCallbacks(&reports);
    service->start();
    BLEDevice::getAdvertising()->addServiceUUID(Service);
    return true;
}
}

bool localBleStart(uint32_t pin,BleCommandSink sink)
{
    if (active.load() || connection.load()!=Disconnected || !sink) return false;
    if (!server && !configure()) return false;
    if (esp_ble_gap_set_security_param(ESP_BLE_SM_SET_STATIC_PASSKEY,&pin,sizeof(pin))!=ESP_OK) return false;
    commandSink=sink;
    pairingPin.store(pin);
    active.store(true);
    BLEDevice::startAdvertising();
    return true;
}

void localBleStop()
{
    if (!active.exchange(false)) return;
    BLEDevice::stopAdvertising();
    const int id=connection.load();
    if (id!=Disconnected) server->disconnect(static_cast<uint16_t>(id));
    uint32_t pin=0;
    pairingPin.store(pin);
    esp_ble_gap_set_security_param(ESP_BLE_SM_CLEAR_STATIC_PASSKEY,&pin,sizeof(pin));
}

bool localBleActive() { return active.load(); }

void localBleReport(const iot_sample_t &sample)
{
    if (!active.load()) return;
    uint8_t bytes[IOT_SAMPLE_BYTES];
    if (!iot_sample_encode(&sample,bytes)) return;
    portENTER_CRITICAL(&reportLock);
    memcpy(telemetry,bytes,sizeof(bytes));
    portEXIT_CRITICAL(&reportLock);
}
