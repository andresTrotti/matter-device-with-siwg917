/*
 *
 *    Copyright (c) 2020 Project CHIP Authors
 *    Copyright (c) 2019 Google LLC.
 *    All rights reserved.
 *
 *    Licensed under the Apache License, Version 2.0 (the "License");
 *    you may not use this file except in compliance with the License.
 *    You may obtain a copy of the License at
 *
 *        http://www.apache.org/licenses/LICENSE-2.0
 *
 *    Unless required by applicable law or agreed to in writing, software
 *    distributed under the License is distributed on an "AS IS" BASIS,
 *    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *    See the License for the specific language governing permissions and
 *    limitations under the License.
 */

/**
 * @file
 * @brief Customer-facing AppTask definition site.
 *
 * Add `*Impl()` overrides here to customize individual AppTask behaviors.
 * Any `*Impl()` you do not override keeps the default AppTask behavior.
 *
 * See the app README ("Override API Reference") for the full list of
 * overridable methods.
 */

#include "CustomerAppTask.h"

#include <app-common/zap-generated/attributes/Accessors.h>
#include <app-common/zap-generated/ids/Attributes.h>
#include <app-common/zap-generated/ids/Clusters.h>
#include <lib/support/logging/CHIPLogging.h>

#include "sl_driver_gpio.h"
#include "sl_si91x_driver_gpio.h"
#include "sl_si91x_power_manager.h"
#include "sl_si91x_rgb_led.h"
#include "sl_si91x_rgb_led_instances.h"

using namespace chip;
using namespace chip::app;
using namespace chip::app::Clusters;

// ---- LED externo controlado por el cluster On/Off del endpoint 5 ----
// GPIO_25 del SiWG917 (BRD2605A). En el driver, el puerto A acepta los pines HP 0..57,
// así que basta con poner el número de GPIO. Cámbialo si conectas el LED en otro pin.
#ifndef ONOFF_LED_ENDPOINT
#define ONOFF_LED_ENDPOINT 5
#endif
#ifndef ONOFF_LED_GPIO_PORT
#define ONOFF_LED_GPIO_PORT SL_GPIO_PORT_A
#endif
#ifndef ONOFF_LED_GPIO_PIN
#define ONOFF_LED_GPIO_PIN 25
#endif
// Color del LED RGB de la placa cuando el endpoint 5 está en ON (0xRRGGBB).
// Ejemplos: 0xFFFFFF blanco, 0xFF0000 rojo, 0x00FF00 verde, 0x0000FF azul.
#ifndef ONOFF_LED_RGB_COLOUR
#define ONOFF_LED_RGB_COLOUR 0xFFFFFF
#endif

namespace {
sl_gpio_t sOnOffLedGpio = { .port = ONOFF_LED_GPIO_PORT, .pin = ONOFF_LED_GPIO_PIN };
bool sKeepAwakeForLed   = false;

// El proyecto es un ICD: el M4 entra en sueño (PS4 -> sleep) y al despertar los GPIO HP
// pierden su configuración (el SDK reinicia los botones por el mismo motivo).
// Por eso el pin se reconfigura antes de cada escritura.
sl_status_t ConfigureOnOffLedGpio()
{
    (void) sl_gpio_driver_init(); // puede devolver "ya inicializado": no es un error
    sl_status_t status = sl_gpio_driver_set_pin_mode(&sOnOffLedGpio, SL_GPIO_MODE_0, 0);
    if (status != SL_STATUS_OK)
    {
        return status;
    }
    // Para GPIO 25..30 (host pads) esta llamada también pasa el pad del NWP al M4.
    sl_si91x_gpio_pin_config_t cfg = { .port_pin = sOnOffLedGpio, .direction = GPIO_OUTPUT };
    return sl_gpio_set_configuration(cfg);
}

// LED RGB de la placa (GPIO 50/51/15). Se reinicializa en cada encendido porque, igual que el
// GPIO externo, pierde la configuración de sus pines cuando el M4 duerme.
void SetBoardRgbLed(bool on)
{
    if (on)
    {
        sl_si91x_simple_rgb_led_init(&led_led0); // reconfigura los pines (deja el color en blanco)
        sl_si91x_simple_rgb_led_set_colour(&led_led0, ONOFF_LED_RGB_COLOUR);
        sl_si91x_simple_rgb_led_on(&led_led0);
    }
    else
    {
        sl_si91x_simple_rgb_led_off(&led_led0);
    }
}

// Mientras el LED está encendido se impide que el M4 duerma; si durmiera, el pin dejaría
// de estar alimentado/configurado y el LED se apagaría.
void SetKeepAwakeForLed(bool keepAwake)
{
    VerifyOrReturn(keepAwake != sKeepAwakeForLed);
    sl_status_t status = keepAwake ? sl_si91x_power_manager_add_ps_requirement(SL_SI91X_POWER_MANAGER_PS4)
                                   : sl_si91x_power_manager_remove_ps_requirement(SL_SI91X_POWER_MANAGER_PS4);
    if (status != SL_STATUS_OK)
    {
        ChipLogError(AppServer, "OnOff LED: fallo en el requisito PS4 del power manager (0x%lx)",
                     static_cast<unsigned long>(status));
        return;
    }
    sKeepAwakeForLed = keepAwake;
}
} // namespace

CustomerAppTask CustomerAppTask::sAppTask;

AppTask & AppTask::GetAppTask()
{
    return CustomerAppTask::GetAppTask();
}

void CustomerAppTask::SetOnOffLed(bool on)
{
    if (on)
    {
        SetKeepAwakeForLed(true);
    }

    sl_status_t status = ConfigureOnOffLedGpio();
    if (status != SL_STATUS_OK)
    {
        ChipLogError(AppServer, "OnOff LED: fallo al configurar el GPIO (0x%lx)", static_cast<unsigned long>(status));
        return;
    }

    status = on ? sl_gpio_driver_set_pin(&sOnOffLedGpio) : sl_gpio_driver_clear_pin(&sOnOffLedGpio);
    SetBoardRgbLed(on);
    if (!on)
    {
        SetKeepAwakeForLed(false);
    }
    if (status != SL_STATUS_OK)
    {
        ChipLogError(AppServer, "OnOff LED: fallo al escribir el GPIO (0x%lx)", static_cast<unsigned long>(status));
        return;
    }
    ChipLogProgress(AppServer, "OnOff LED (endpoint %u) -> %s", ONOFF_LED_ENDPOINT, on ? "ON (3V3)" : "OFF (0V)");
}

CHIP_ERROR CustomerAppTask::AppInitImpl()
{
    CHIP_ERROR err = AppTask::AppInit();

    // Sincroniza el LED con el valor actual del atributo OnOff (persistido o por defecto).
    bool onOff = false;
    chip::DeviceLayer::PlatformMgr().LockChipStack();
    Protocols::InteractionModel::Status st = OnOff::Attributes::OnOff::Get(ONOFF_LED_ENDPOINT, &onOff);
    chip::DeviceLayer::PlatformMgr().UnlockChipStack();
    SetOnOffLed(st == Protocols::InteractionModel::Status::Success && onOff);

    return err;
}

void CustomerAppTask::DMPostAttributeChangeCallbackImpl(const ConcreteAttributePath & attributePath, uint8_t type,
                                                        uint16_t size, uint8_t * value)
{
    if (attributePath.mEndpointId == ONOFF_LED_ENDPOINT && attributePath.mClusterId == OnOff::Id &&
        attributePath.mAttributeId == OnOff::Attributes::OnOff::Id && value != nullptr)
    {
        SetOnOffLed(*value != 0);
    }

    // Mantiene el comportamiento por defecto (logs de Identify, etc.)
    AppTask::DMPostAttributeChangeCallback(attributePath, type, size, value);
}
