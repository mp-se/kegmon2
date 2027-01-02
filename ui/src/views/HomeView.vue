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

    <div v-if="status" class="overflow-hidden text-center">
      <div class="row gy-4">
        <template v-for="(scale, index) in status.scales" :key="`measurement-${index}`">
          <div :class="getTapClass()" v-if="global.feature.no_scales > index">
            <BsCard header="Measurement" color="info" :title="config.beers[index].beer_name">
              <p class="text-center position-relative">
                <BsProgress :progress="tapProgressArray[index]"></BsProgress>
                <span class="position-absolute top-50 start-50 translate-middle text-black"
                  >{{ tapProgressArray[index] }}%</span
                >
              </p>
              <p class="text-center">
                <template v-if="scale.sampling_rate && scale.sampling_rate === 10">
                  ADC: <span class="badge bg-warning">Slow</span>
                  <br />
                </template>
                <template v-if="scale.sampling_rate && scale.sampling_rate === 80">
                  ADC: <span class="badge bg-success">Fast</span>
                  <br />
                </template>
                <template v-if="scale.sampling_rate === undefined || scale.sampling_rate === 0">
                  ADC: <span class="badge bg-secondary">Unknown</span>
                  <br />
                </template>
                Volume: {{ scale.stable_volume }} {{ kegVolumeUnit }}<br />
                Weight: {{ scale.beer_weight }} {{ config.getWeightUnit }}<br />
                ABV: {{ config.beers[index].beer_abv }}% EBC:
                {{ config.beers[index].beer_ebc }} IBU: {{ config.beers[index].beer_ibu }}
              </p>
            </BsCard>
          </div>
        </template>
        <p></p>
      </div>

      <div class="row gy-4">
        <template v-for="(scale, index) in status.scales" :key="`glasses-${index}`">
          <div :class="getTapClass()" v-if="global.feature.no_scales > index">
            <BsCard header="Measurement" color="info" :title="config.beers[index].beer_name">
              <p class="text-center">
                Glasses left: {{ calculateGlassesLeft(scale) }}<br />
                <template v-if="getScaleTemperature(index) !== null">
                  Temperature: {{ getScaleTemperature(index) }} {{ config.getTempUnit }}<br />
                </template>
                <template v-if="scale.last_pour_volume && !isNaN(scale.last_pour_volume)">
                  Last pour: {{ scale.last_pour_volume }} {{ config.getVolumeUnit }}
                </template>
              </p>
              <hr />
              <p class="text-center small mb-0">
                <template v-for="event in getLastEvents(index)" :key="event.timestamp_ms">
                  <div class="mb-1">
                    <strong>{{ event.name }}&nbsp;</strong>
                    <span class="text-muted">({{ getRelativeTime(event.timestamp_ms) }})</span>
                  </div>
                </template>
              </p>
            </BsCard>
          </div>
        </template>
        <p></p>
      </div>

      <div class="row gy-4">
        <div class="col-md-4" v-if="status.ha != {} && config.mqtt_target != ''">
          <BsCard header="Push" color="secondary" title="Home Assistant">
            <p class="text-center">{{ pushHomeAssistant }}</p>
          </BsCard>
        </div>

        <div
          class="col-md-4"
          v-if="status.brewspy != {} && config.brewspy_tokens.some((token) => token != '')"
        >
          <BsCard header="Push" color="secondary" title="Brewspy">
            <p class="text-center">{{ pushBrewspy }}</p>
          </BsCard>
        </div>

        <div class="col-md-4" v-if="status.barhelper != {} && config.barhelper_apikey != ''">
          <BsCard header="Push" color="secondary" title="Barhelper">
            <p class="text-center">{{ pushBarhelper }}</p>
          </BsCard>
        </div>

        <template v-for="(keg, index) in brewGraphKegs" :key="'bg' + index">
          <div class="col-md-4" v-if="keg.configured">
            <BsCard header="Push" color="secondary" :title="'BrewGraph keg ' + (index + 1)">
              <p class="text-center">{{ pushBrewGraph(keg) }}</p>
            </BsCard>
          </div>
        </template>

        <div class="col-md-4" v-if="status.pressure_unit">
          <BsCard header="Sensor" title="Pressure">
            <p class="text-center">{{ pressureText }}</p>
          </BsCard>
        </div>

        <div class="col-md-4">
          <BsCard header="Device" title="WIFI">
            <p class="text-center">{{ status.rssi }} dBm - {{ status.wifi_ssid }}</p>
          </BsCard>
        </div>

        <div class="col-md-4">
          <BsCard header="Device" title="IP Address">
            <p class="text-center">
              {{ status.ip }}
            </p>
          </BsCard>
        </div>

        <div class="col-md-4">
          <BsCard header="Device" title="Memory">
            <p class="text-center">
              Free: {{ status.free_heap }} kb, Total: {{ status.total_heap }} kb
            </p>
          </BsCard>
        </div>

        <div class="col-md-4">
          <BsCard header="Device" title="Software version">
            <p class="text-center">
              Firmware: {{ global.app_ver }} ({{ global.app_build }}) UI: {{ global.uiVersion }} ({{
                global.uiBuild
              }})
            </p>
          </BsCard>
        </div>

        <div class="col-md-4">
          <BsCard header="Device" title="Platform">
            <p class="text-center">
              <span class="badge text-bg-secondary">{{ global.platform }}</span>
            </p>
          </BsCard>
        </div>

        <div class="col-md-4">
          <BsCard header="Device" title="Device ID">
            <p class="text-center">{{ status.id }}</p>
          </BsCard>
        </div>

        <div class="col-md-4">
          <BsCard header="Device" title="Uptime">
            <p class="text-center">
              {{ status.uptime_days }} days {{ status.uptime_hours }} hours
              {{ status.uptime_minutes }} minutes {{ status.uptime_seconds }} seconds
            </p>
          </BsCard>
        </div>
      </div>
    </div>
  </div>
</template>

<script setup>
import { ref, computed, onBeforeMount, onBeforeUnmount } from 'vue'
import { status, global, config } from '@/modules/pinia'
import { logDebug, logError } from '@mp-se/espframework-ui-components'
import { formatPressure } from '@/modules/pressure'

const polling = ref(null)

const pressureText = computed(() => formatPressure(status.pressure, status.pressure_unit))

const getTapClass = () => {
  const noKegs = global.feature.no_scales
  if (noKegs >= 4) return 'col-md-3'
  if (noKegs === 3) return 'col-md-4'
  if (noKegs === 2) return 'col-md-6'
  return 'col-md-12'
}

// Format an age in milliseconds as e.g. "45s", "12m 5s", "3h 2m" or "2d 4h".
const formatAge = (ms) => {
  const s = Math.max(0, Math.round(ms / 1000))
  if (s < 60) return s + 's'
  const m = Math.floor(s / 60)
  if (m < 60) return m + 'm ' + (s % 60) + 's'
  const h = Math.floor(m / 60)
  if (h < 24) return h + 'h ' + (m % 60) + 'm'
  return Math.floor(h / 24) + 'd ' + (h % 24) + 'h'
}

const pushHomeAssistant = computed(() => {
  if (status.ha.push_used) {
    return (
      'Updated ' +
      formatAge(status.ha.push_age) +
      ' ago, ' +
      (status.ha.push_status ? 'Success' : 'Failed, error ' + status.ha.push_code)
    )
  }

  return 'Not updated'
})

const pushBrewspy = computed(() => {
  if (status.brewspy.push_used) {
    return (
      'Updated ' +
      formatAge(status.brewspy.push_age) +
      ' ago, ' +
      (status.brewspy.push_status ? 'Success' : 'Failed, error ' + status.brewspy.push_code)
    )
  }

  return 'Not updated'
})

// Status is reported per keg since each keg has its own token.
const brewGraphKegs = computed(() => status.brewgraph?.kegs || [])

const pushBrewGraph = (keg) => {
  if (!keg.push_used) return 'Not updated'
  return (
    'Updated ' +
    formatAge(keg.push_age) +
    ' ago, ' +
    (keg.push_status ? 'Success' : 'Failed, error ' + keg.push_code)
  )
}

const pushBarhelper = computed(() => {
  if (status.barhelper.push_used) {
    var payload = status.barhelper.push_response
    // Check for a faulty payload and fix it so we can parse it.
    if (payload.search('"volume:') != -1) {
      payload = payload.replace('volume:', 'volume":')
      payload = payload.replace('"\n', ',\n')
    }

    var message = ''

    try {
      var json = JSON.parse(payload)
      message = json.message
      logDebug('HomeView.pushBarhelper()', json)
    } catch (e) {
      logError('HomeView.pushBarhelper()', e, payload)
    }

    return (
      'Updated ' +
      formatAge(status.barhelper.push_age) +
      ' ago, ' +
      (status.barhelper.push_status ? 'Success' : 'Failed, error ' + status.barhelper.push_code) +
      ', ' +
      message
    )
  }

  return 'Not updated'
})

function clampProgress(n) {
  if (typeof n !== 'number' || !isFinite(n) || isNaN(n)) return 0
  return Math.min(100, Math.max(0, Math.round(n)))
}

// Beer left in the keg is shown in liters (or fl. oz), pours in cl (or fl. oz)
const kegVolumeUnit = computed(() => (config.isVolumeUsOz || config.isVolumeUkOz ? 'fl. oz' : 'L'))

// The firmware reports the number of glasses left (stable volume / glass volume)
const calculateGlassesLeft = (scale) => {
  const glasses = Number(scale?.glass)
  if (!isFinite(glasses) || glasses <= 0) return 0
  return Math.floor(glasses)
}

const getScaleTemperature = (scaleIndex) => {
  const tempSensorId = config.scales[scaleIndex]?.temp_sensor_id
  if (!tempSensorId) return null
  const sensor = status.sensors.find((s) => s.id === tempSensorId)
  return sensor ? sensor.temperature : null
}

const getLastEvents = (scaleIndex) => {
  return status.getLastEventsForScale(scaleIndex, 2)
}

const getRelativeTime = (timestamp_ms) => {
  return status.getRelativeTime(timestamp_ms)
}

const tapProgressArray = computed(() => {
  return config.beers.map((_, index) => {
    const scale = status.scales[index]
    if (!scale || !scale.keg_volume_l || scale.keg_volume_l <= 0) return 0
    return clampProgress((scale.stable_volume_l / scale.keg_volume_l) * 100)
  })
})

async function refresh() {
  await status.load()
}

onBeforeMount(() => {
  refresh()
  polling.value = setInterval(refresh, 4000)
})

onBeforeUnmount(() => {
  clearInterval(polling.value)
})
</script>
