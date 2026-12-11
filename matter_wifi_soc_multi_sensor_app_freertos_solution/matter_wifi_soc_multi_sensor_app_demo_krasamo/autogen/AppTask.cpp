/*
- Copyright (c) 2024 Project CHIP Authors
- All rights reserved.
 */

#include "sl_driver_gpio.h"
#if (SL_MATTER_GN_BUILD == 0)
#include "sl_matter_sensor_config.h"
#endif // SL_MATTER_GN_BUILD

#include "AppTask.h"
#include "AppConfig.h"
#include "AppEvent.h"
#include "CustomerAppTask.h"
#include "LEDWidget.h"
#include "SensorConfig.h"
#include <app-common/zap-generated/ids/Attributes.h>
#include <app-common/zap-generated/ids/Clusters.h>
#include <app/ConcreteAttributePath.h>
#include <app/clusters/occupancy-sensor-server/CodegenIntegration.h>
#include <app/clusters/relative-humidity-measurement-server/CodegenIntegration.h>
#include <app/clusters/temperature-measurement-server/CodegenIntegration.h>
#include <app/data-model-provider/AttributeChangeListener.h>
#include <app/server/Server.h>
#include <app/util/attribute-storage.h>
#include <assert.h>
#include <cmsis_os2.h>
#include <data-model-providers/codegen/CodegenDataModelProvider.h>
#include <lib/support/CodeUtils.h>
#include <lib/support/logging/CHIPLogging.h>
#include <platform/CHIPDeviceLayer.h>
#include <platform/silabs/platformAbstraction/SilabsPlatform.h>
#include <platform/PlatformError.h>
#include <setup_payload/OnboardingCodesUtil.h>
#include <setup_payload/QRCodeSetupPayloadGenerator.h>
#include <setup_payload/SetupPayload.h>
#include <sl_cmsis_os2_common.h>

#include "sl_si91x_driver_gpio.h"
#include "sl_gpio_board.h"
#include "rsi_debug.h"

#if defined(SL_MATTER_USE_SI70XX_SENSOR) && SL_MATTER_USE_SI70XX_SENSOR
#include <Si70xxSensor.h>
#else
#include <crypto/RandUtils.h>
#endif // defined(SL_MATTER_USE_SI70XX_SENSOR) && SL_MATTER_USE_SI70XX_SENSOR

#if defined(DISPLAY_ENABLED) && DISPLAY_ENABLED
#include <SensorsUI.h>
#endif

// Configuración para GPIO 25 (Port 0, Pin 25) en BRD2605A
static sl_si91x_gpio_pin_config_t sl_gpio_pin_config = { 
    { (sl_gpio_port_t)0, 25 }, 
    GPIO_OUTPUT 
};

void gpio_custom_pin_init(void)
{
    sl_status_t status;

    status = sl_gpio_driver_init();
    if (status != SL_STATUS_OK && status != SL_STATUS_ALREADY_INITIALIZED) {
        ChipLogError(AppServer, "sl_gpio_driver_init error: 0x%lx", status);
        return;
    }

    // Habilitar el pad físico en el Si91x
    status = sl_si91x_gpio_driver_enable_pad_selection(sl_gpio_pin_config.port_pin.pin);
    if (status != SL_STATUS_OK) {
        ChipLogError(AppServer, "enable_pad_selection error: 0x%lx", status);
        return;
    }

    // Configurar dirección como salida (ya establece modo GPIO)
    status = sl_gpio_set_configuration(sl_gpio_pin_config);
    if (status != SL_STATUS_OK) {
        ChipLogError(AppServer, "sl_gpio_set_configuration error: 0x%lx", status);
        return;
    }

    // Configurar fuerza de corriente a 8 mA
    sl_si91x_gpio_driver_select_pad_driver_strength(
        sl_gpio_pin_config.port_pin.pin,
        (sl_si91x_gpio_driver_strength_select_t)GPIO_EIGHT_MILLI_AMPS);

    // Iniciar en estado bajo (0V)
    sl_gpio_clear_pin_output(sl_gpio_pin_config.port_pin.port, sl_gpio_pin_config.port_pin.pin);

    ChipLogProgress(AppServer, ">>> GPIO 25 inicializado correctamente <<<");
}

using namespace chip;
using namespace chip::app;
using namespace chip::app::Clusters;
using namespace chip::DeviceLayer;
using namespace chip::DeviceLayer::Silabs;
using namespace chip::Protocols::InteractionModel;

namespace {

LEDWidget sOccupancyLed;

enum class ButtonTypes : uint8_t
{
    kFunctionButton    = 0,
    kApplicationButton = 1,
};

constexpr EndpointId kOccupancySensorEndpoint   = OCCUPANCY_SENSOR_ENDPOINT;
constexpr EndpointId kTemperatureSensorEndpoint = TEMPERATURE_SENSOR_ENDPOINT;
constexpr EndpointId kHumiditySensorEndpoint    = HUMIDITY_SENSOR_ENDPOINT;

#if SL_MATTER_SENSOR_REPORT_THRESHOLD > 0
static_assert((SL_MATTER_SENSOR_REPORT_THRESHOLD <= std::numeric_limits<uint8_t>::max()),
              "The value for SL_MATTER_SENSOR_REPORT_THRESHOLD is greater to the allowed maximum value (255).");
#endif // SL_MATTER_SENSOR_REPORT_THRESHOLD > 0
static_assert((SL_MATTER_SENSOR_REPORT_THRESHOLD >= std::numeric_limits<uint8_t>::min()),
              "The value for SL_MATTER_SENSOR_REPORT_THRESHOLD is inferior to the allowed minimum value (0).");
constexpr uint8_t kAttributeChangeReportThreshold = (SL_MATTER_SENSOR_REPORT_THRESHOLD);

static_assert((std::numeric_limits<uint32_t>::min() <= SL_MATTER_SENSOR_TIMER_PERIOD_S),
              "The value for SL_MATTER_SENSOR_TIMER_PERIOD_S is inferior to the allowed minimum value (0).");
static_assert((SL_MATTER_SENSOR_TIMER_PERIOD_S <= std::numeric_limits<uint32_t>::max()),
              "The value for SL_MATTER_SENSOR_TIMER_PERIOD_S is greater to the allowed minimum value (4294967295).");
constexpr chip::System::Clock::Seconds32 kSensorReadPeriod = chip::System::Clock::Seconds32(SL_MATTER_SENSOR_TIMER_PERIOD_S);

uint16_t mLastReportedHumidityValue   = 0;
int16_t mLastReportedTemperatureValue = 0;
bool isInitialised                    = false;

CustomerAppTask & AppInstance()
{
    return CustomerAppTask::GetAppTask();
}

TemperatureMeasurementCluster * GetTemperatureCluster()
{
    return TemperatureMeasurement::FindClusterOnEndpoint(kTemperatureSensorEndpoint);
}

RelativeHumidityMeasurementCluster * GetHumidityCluster()
{
    return RelativeHumidityMeasurement::FindClusterOnEndpoint(kHumiditySensorEndpoint);
}

} // namespace

CHIP_ERROR AppTask::AppInit()
{
    CHIP_ERROR err = CHIP_NO_ERROR;
    GetPlatform().SetButtonsCb(CustomerAppTask::ButtonEventHandler);

    // Inicializar el GPIO físico una única vez aquí
    gpio_custom_pin_init();

    // Asignar a la clase base para que los temporizadores de animación sigan funcionando
    BaseApplication::sAppActionLed = &sOccupancyLed;

    err = AppInstance().InitSensorManager();
    if (err != CHIP_NO_ERROR)
    {
        ChipLogError(AppServer, "InitSensorManager failed");
        appError(err);
    }

    return err;
}

CHIP_ERROR AppTask::StartAppTask()
{
    return BaseApplication::StartAppTask(AppTaskMain);
}

void AppTask::AppTaskMain(void * pvParameter)
{
    AppEvent event;
    osMessageQueueId_t sAppEventQueue = *(static_cast<osMessageQueueId_t *>(pvParameter));

    CHIP_ERROR err = GetAppTask().Init();
    if (err != CHIP_NO_ERROR)
    {
        ChipLogError(AppServer, "AppTask Init Failed!");
        appError(err);
    }

    ChipLogProgress(AppServer, "AppTask started.");

    while (true)
    {
        osStatus_t eventReceived = osMessageQueueGet(sAppEventQueue, &event, NULL, osWaitForever);
        while (eventReceived == osOK)
        {
            GetAppTask().DispatchEvent(&event);
            eventReceived = osMessageQueueGet(sAppEventQueue, &event, NULL, 0);
        }
    }
}

#ifdef DISPLAY_ENABLED
void AppTask::UpdateDisplay()
{
    mCurrentSensorUI =
        static_cast<kSensorUIEnum>((static_cast<uint8_t>(mCurrentSensorUI) + 1) % static_cast<uint8_t>(kSensorUIEnum::kCount));
    UpdateSensorDisplay();
}

void AppTask::UpdateSensorDisplay()
{
    switch (mCurrentSensorUI)
    {
    case kSensorUIEnum::kOccupancySensor:
        GetLCD().SetCustomUI(nullptr);
        GetLCD().WriteDemoUI(IsOccupancyDetected());
        break;
    case kSensorUIEnum::kSensor:
        GetLCD().SetCustomUI(SensorsUI::SensorUI);
        GetLCD().WriteDemoUI();
        break;
    case kSensorUIEnum::kStatusScreen:
        BaseApplication::UpdateLCDStatusScreen();
        GetLCD().WriteStatus();
        break;
#ifdef QR_CODE_ENABLED
    case kSensorUIEnum::kQrCode:
        GetLCD().ShowQRCode(true);
        break;
#endif
    default:
        break;
    }
}
#endif // DISPLAY_ENABLED

void AppTask::ButtonEventHandler(uint8_t button, uint8_t btnAction)
{
    AppEvent button_event           = {};
    button_event.Type               = AppEvent::kEventType_Button;
    button_event.ButtonEvent.Action = btnAction;

    switch (ButtonTypes(button))
    {
    case ButtonTypes::kFunctionButton:
        button_event.Handler = BaseApplication::ButtonHandler;
        GetAppTask().PostEvent(&button_event);
        break;
    case ButtonTypes::kApplicationButton:
        if (SilabsPlatform::ButtonAction(btnAction) == SilabsPlatform::ButtonAction::ButtonPressed)
        {
            button_event.Handler = CustomerAppTask::ProcessButtonEvent;
            GetAppTask().PostEvent(&button_event);
        }
        break;

    default:
        return;
    }
}

void AppTask::ProcessButtonEvent(AppEvent * aEvent)
{
    VerifyOrReturn(aEvent != nullptr);
    VerifyOrReturn(aEvent->Type == AppEvent::kEventType_Button);

    TEMPORARY_RETURN_IGNORED DeviceLayer::PlatformMgr().ScheduleWork([](intptr_t arg) {
        OccupancySensingCluster * cluster = OccupancySensing::FindClusterOnEndpoint(kOccupancySensorEndpoint);
        VerifyOrReturn(cluster != nullptr);
        bool state = cluster->IsOccupied();
        cluster->SetOccupancy(!state);
    });
}

void AppTask::OnAttributeChanged(const ConcreteAttributePath & path, DataModel::AttributeChangeType)
{
    // Filtrar Endpoint 5, Clúster On/Off y específicamente el atributo OnOff
    if (path.mEndpointId == 5 &&
        path.mClusterId == Clusters::OnOff::Id &&
        path.mAttributeId == Clusters::OnOff::Attributes::OnOff::Id)
    {
        bool onOffState = false;
        Protocols::InteractionModel::Status attrStatus =
            Clusters::OnOff::Attributes::OnOff::Get(path.mEndpointId, &onOffState);

        if (attrStatus != Protocols::InteractionModel::Status::Success) {
            ChipLogError(AppServer, "Error leyendo atributo OnOff en EP 5");
            return;
        }

        if (onOffState) {
            sl_gpio_set_pin_output(sl_gpio_pin_config.port_pin.port, sl_gpio_pin_config.port_pin.pin);
        } else {
            sl_gpio_clear_pin_output(sl_gpio_pin_config.port_pin.port, sl_gpio_pin_config.port_pin.pin);
        }

        ChipLogProgress(AppServer, ">>> Endpoint 5 OnOff: %s (GPIO 25 actualizado) <<<", onOffState ? "ON" : "OFF");
        return;
    }
}

void AppTask::SensorAttributeUpdateEvent(AppEvent * aEvent)
{
    VerifyOrReturn(aEvent != nullptr);
    VerifyOrReturn(aEvent->Type == AppEvent::kEventType_SensorAttributeUpdate);

#ifdef DISPLAY_ENABLED
    GetAppTask().UpdateSensorDisplay();
#endif // DISPLAY_ENABLED
}

void AppTask::OccupancyAttributeUpdateEvent(AppEvent * aEvent)
{
    VerifyOrReturn(aEvent != nullptr);
    VerifyOrReturn(aEvent->Type == AppEvent::kEventType_OccupancyAttributeUpdate);

#ifdef DISPLAY_ENABLED
    GetAppTask().UpdateSensorDisplay();
#endif // DISPLAY_ENABLED
}

void AppTask::TriggerSensorAction(chip::System::Layer * aLayer, void * aAppState)
{
    VerifyOrDieWithMsg(isInitialised, AppServer, "Sensor Action triggered before Sensor Manager initialised!");

    int16_t temperature = 0;
    uint16_t humidity   = 0;

    VerifyOrReturn(AppInstance().GetTemperatureAndHumidity(temperature, humidity) == CHIP_NO_ERROR);

    if (abs(mLastReportedTemperatureValue - temperature) > kAttributeChangeReportThreshold)
    {
        mLastReportedTemperatureValue = temperature;
    }
    {
        DataModel::Nullable<int16_t> tempVal;
        tempVal.SetNonNull(temperature);
        VerifyOrReturn(TemperatureMeasurement::SetMeasuredValue(kTemperatureSensorEndpoint, tempVal) == CHIP_NO_ERROR);
    }

    if (abs(mLastReportedHumidityValue - humidity) > kAttributeChangeReportThreshold)
    {
        mLastReportedHumidityValue = humidity;
    }
    {
        DataModel::Nullable<uint16_t> humVal;
        humVal.SetNonNull(humidity);
        VerifyOrReturn(RelativeHumidityMeasurement::SetMeasuredValue(kHumiditySensorEndpoint, humVal) == CHIP_NO_ERROR);
    }

    VerifyOrDieWithMsg(aLayer->StartTimer(kSensorReadPeriod, CustomerAppTask::TriggerSensorAction, nullptr) == CHIP_NO_ERROR,
                       AppServer, "Failed to start recurring timer!");
}

CHIP_ERROR AppTask::GetTemperatureAndHumidity(int16_t & temperature, uint16_t & humidity)
{
#if defined(SL_MATTER_USE_SI70XX_SENSOR) && SL_MATTER_USE_SI70XX_SENSOR
    sl_status_t status = Si70xxSensor::GetSensorData(humidity, temperature);
    if (status != SL_STATUS_OK)
    {
        ChipLogError(AppServer, "Failed to read sensor data: %lx", status);
        return MATTER_PLATFORM_ERROR(status);
    }
#else
    TemperatureMeasurementCluster * tempCluster = GetTemperatureCluster();
    DataModel::Nullable<int16_t> maxTempMeasuredValue =
        (tempCluster != nullptr) ? tempCluster->GetMaxMeasuredValue() : DataModel::Nullable<int16_t>{};

    RelativeHumidityMeasurementCluster * rhCluster = GetHumidityCluster();
    DataModel::Nullable<uint16_t> maxMeasuredHumidityValue =
        (rhCluster != nullptr) ? rhCluster->GetMaxMeasuredValue() : DataModel::Nullable<uint16_t>{};

    DataModel::Nullable<int16_t> currentTempValue;
    if (tempCluster != nullptr)
    {
        currentTempValue = tempCluster->GetMeasuredValue();
    }
    if (currentTempValue.IsNull())
    {
        currentTempValue.SetNonNull(Crypto::GetRandU16() % maxTempMeasuredValue.Value());
    }

    DataModel::Nullable<uint16_t> currentHumidityValue;
    if (rhCluster != nullptr)
    {
        currentHumidityValue = rhCluster->GetMeasuredValue();
    }
    if (currentHumidityValue.IsNull())
    {
        currentHumidityValue.SetNonNull(Crypto::GetRandU16() % maxMeasuredHumidityValue.Value());
    }

    if (kAttributeChangeReportThreshold > 3)
    {
        humidity    = (currentHumidityValue.Value() + kAttributeChangeReportThreshold / 3) % maxMeasuredHumidityValue.Value();
        temperature = (currentTempValue.Value() + kAttributeChangeReportThreshold / 3) % maxTempMeasuredValue.Value();
    }
    else
    {
        humidity    = (currentHumidityValue.Value() + 1) % maxMeasuredHumidityValue.Value();
        temperature = (currentTempValue.Value() + 1) % maxTempMeasuredValue.Value();
    }
#endif // defined(SL_MATTER_USE_SI70XX_SENSOR) && SL_MATTER_USE_SI70XX_SENSOR

    return CHIP_NO_ERROR;
}

CHIP_ERROR AppTask::InitSensorManager()
{
#if defined(SL_MATTER_USE_SI70XX_SENSOR) && SL_MATTER_USE_SI70XX_SENSOR
    VerifyOrDieWithMsg(Si70xxSensor::Init() == SL_STATUS_OK, AppServer, "Failed to initialize the sensor!");
#endif // defined(SL_MATTER_USE_SI70XX_SENSOR) && SL_MATTER_USE_SI70XX_SENSOR

    DeviceLayer::PlatformMgr().LockChipStack();
    CodegenDataModelProvider::Instance().RegisterAttributeChangeListener(AppInstance());
    DeviceLayer::PlatformMgr().UnlockChipStack();

    isInitialised = true;

    VerifyOrDieWithMsg(DeviceLayer::PlatformMgr().ScheduleWork([](intptr_t arg) {
        CustomerAppTask::TriggerSensorAction(&chip::DeviceLayer::SystemLayer(), nullptr);
    }) == CHIP_NO_ERROR,
                       AppServer, "Failed to schedule the first SensorCallback!");

    return CHIP_NO_ERROR;
}

Status AppTask::GetMeasuredTemperature(DataModel::Nullable<int16_t> & value)
{
    TemperatureMeasurementCluster * cluster = GetTemperatureCluster();
    VerifyOrReturnError(cluster != nullptr, Status::UnsupportedEndpoint);
    value = cluster->GetMeasuredValue();
    return Status::Success;
}

Status AppTask::GetMaxMeasuredTemperature(DataModel::Nullable<int16_t> & value)
{
    TemperatureMeasurementCluster * cluster = GetTemperatureCluster();
    VerifyOrReturnError(cluster != nullptr, Status::UnsupportedEndpoint);
    value = cluster->GetMaxMeasuredValue();
    return Status::Success;
}

Status AppTask::GetMinMeasuredTemperature(DataModel::Nullable<int16_t> & value)
{
    TemperatureMeasurementCluster * cluster = GetTemperatureCluster();
    VerifyOrReturnError(cluster != nullptr, Status::UnsupportedEndpoint);
    value = cluster->GetMinMeasuredValue();
    return Status::Success;
}

Status AppTask::GetMeasuredHumidity(DataModel::Nullable<uint16_t> & value)
{
    RelativeHumidityMeasurementCluster * cluster = GetHumidityCluster();
    VerifyOrReturnError(cluster != nullptr, Status::UnsupportedEndpoint);
    value = cluster->GetMeasuredValue();
    return Status::Success;
}

Status AppTask::GetMaxMeasuredHumidity(DataModel::Nullable<uint16_t> & value)
{
    RelativeHumidityMeasurementCluster * cluster = GetHumidityCluster();
    VerifyOrReturnError(cluster != nullptr, Status::UnsupportedEndpoint);
    value = cluster->GetMaxMeasuredValue();
    return Status::Success;
}

Status AppTask::GetMinMeasuredHumidity(DataModel::Nullable<uint16_t> & value)
{
    RelativeHumidityMeasurementCluster * cluster = GetHumidityCluster();
    VerifyOrReturnError(cluster != nullptr, Status::UnsupportedEndpoint);
    value = cluster->GetMinMeasuredValue();
    return Status::Success;
}

bool AppTask::IsOccupancyDetected()
{
    DeviceLayer::PlatformMgr().LockChipStack();
    OccupancySensingCluster * cluster = OccupancySensing::FindClusterOnEndpoint(kOccupancySensorEndpoint);
    bool occupied = (cluster != nullptr) ? cluster->IsOccupied() : false;
    DeviceLayer::PlatformMgr().UnlockChipStack();

    return occupied;
}

void AppTask::DMPostAttributeChangeCallback(const chip::app::ConcreteAttributePath & attributePath, uint8_t type, uint16_t size,
                                            uint8_t * value)
{
    ClusterId clusterId     = attributePath.mClusterId;
    AttributeId attributeId = attributePath.mAttributeId;

    switch (clusterId)
    {
    case Clusters::Identify::Id:
        ChipLogProgress(Zcl, "Identify attribute ID: " ChipLogFormatMEI " Type: %u Value: %u, length %u",
                        ChipLogValueMEI(attributeId), type, *value, size);
        break;

    default:
        break;
    }
}