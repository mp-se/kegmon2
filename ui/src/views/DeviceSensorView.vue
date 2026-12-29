<!--
 * Kegmon
 * Copyright (c) 2024-2026 Magnus
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Alternatively, this software may be used under the terms of a
 * commercial license. See LICENSE_COMMERCIAL for details.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 -->

<template>
  <div class="container">
    <p></p>
    <p class="h2">Device - Sensor</p>
    <hr />

    <form @submit.prevent="save" class="needs-validation" novalidate>
      <p class="h5">Pressure</p>
      <p class="text-muted">
        Gas line pressure sensor (XIDIBEI XDB401, I2C on the extension connector). The sensor is
        read every 30 seconds. Changes take effect after a restart. The unit is set under
        Device - Settings.
      </p>

      <div class="row gy-3">
        <div class="col-md-6">
          <BsSelect
            v-model="config.extra_sensor_type"
            width="12"
            :options="sensorOptions"
            label="Sensor"
            :disabled="global.disabled"
          />
        </div>
        <div class="col-md-6">
          <BsInputReadonly
            :model-value="Number(config.extra_sensor_offset).toFixed(2)"
            unit="kPa"
            label="Zero offset"
            width="12"
            :disabled="global.disabled"
          ></BsInputReadonly>
        </div>

        <div class="col-md-12">
          <button
            @click="calibrate()"
            type="button"
            class="btn btn-secondary"
            data-test="pressure-calibrate"
            :disabled="global.disabled || !config.extra_sensor_type"
          >
            &nbsp;Calibrate zero
          </button>
        </div>
      </div>

      <div class="row gy-2">
        <div class="col-md-12">
          <hr />
        </div>
        <div class="col-md-12">
          <button
            type="submit"
            class="btn btn-primary w-2"
            :disabled="global.disabled || !global.configChanged"
          >
            <span
              class="spinner-border spinner-border-sm"
              role="status"
              aria-hidden="true"
              :hidden="!global.disabled"
            ></span>
            &nbsp;Save</button
          >&nbsp;

          <button
            @click="restart()"
            type="button"
            class="btn btn-secondary"
            :disabled="global.disabled"
          >
            &nbsp;Restart device
          </button>
        </div>
      </div>
    </form>
  </div>
</template>

<script setup>
import { ref } from 'vue'
import { validateCurrentForm } from '@mp-se/espframework-ui-components'
import { global, config, status } from '@/modules/pinia'
import { sharedHttpClient as http, logError } from '@mp-se/espframework-ui-components'

// Values match ExtraSensorType in the firmware. Serving pressure is 0.8 - 1.2
// bar and carbonation up to 3 bar, so only sensors that fit that are listed.
const sensorOptions = ref([
  { label: 'None', value: 0 },
  { label: 'Pressure XIDIBEI XDB401, 0 - 0.2 MPa (serving only)', value: 1 },
  { label: 'Pressure XIDIBEI XDB401, 0 - 0.4 MPa', value: 2 },
  { label: 'Pressure XIDIBEI XDB401, 0 - 0.5 MPa', value: 3 }
])

const save = () => {
  if (!validateCurrentForm()) return

  config.saveAll()
}

// The device averages a few readings from its main loop, so wait a moment
// before reading the new offset back.
const calibrate = async () => {
  global.clearMessages()
  global.disabled = true

  try {
    const json = await http.getJson('api/pressure/calibrate')

    if (json.success) {
      await new Promise((resolve) => setTimeout(resolve, 3000))
      await config.load()
      await status.load()
      global.messageSuccess = 'Pressure sensor calibrated'
    } else {
      global.messageError = json.message
    }
  } catch (err) {
    logError('DeviceSensorView.calibrate()', err)
    global.messageError = 'Failed to calibrate the pressure sensor'
  } finally {
    global.disabled = false
  }
}

async function restart() {
  await config.restart()
}
</script>
