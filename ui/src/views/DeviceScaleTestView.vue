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
    <p class="h2">Device - Scale test</p>
    <hr />

    <div class="row">
      <div class="col-md-12">
        <p class="h3">Scales</p>
        <p>
          The live weight of each scale. Use <b>Zero</b> to set a new zero point while keeping the
          calibration. The scale must be empty, so the button is disabled when it reads more than
          {{ ZERO_MAX_KG }} kg.
        </p>
      </div>

      <div class="col-md-12">
        <table class="table table-sm align-middle">
          <thead>
            <tr>
              <th>Scale</th>
              <th>State</th>
              <th>Weight ({{ config.weight_unit }})</th>
              <th>Signal</th>
              <th></th>
            </tr>
          </thead>
          <tbody>
            <tr v-for="s in connectedScales" :key="s.index">
              <td>{{ s.index + 1 }}</td>
              <td>{{ s.state }}</td>
              <td>
                <span v-if="typeof s.weight === 'number'">{{
                  toDisplay(s.weight).toFixed(3)
                }}</span>
                <span v-else>-</span>
              </td>
              <td>{{ s.signal_quality !== undefined ? s.signal_quality + ' %' : '-' }}</td>
              <td>
                <button
                  @click="zero(s.index)"
                  type="button"
                  class="btn btn-secondary btn-sm"
                  :disabled="busy || !canZero(s.weight)"
                >
                  Zero
                </button>
              </td>
            </tr>
            <tr v-if="!connectedScales.length">
              <td colspan="5">No scales reported yet.</td>
            </tr>
          </tbody>
        </table>
      </div>
    </div>

    <div class="row">
      <hr />
      <div class="col-md-12">
        <p class="h3">Test with weights</p>
        <p>
          Select a scale, put a known weight on it (or nothing, with the weight set to 0) and press
          Measure. The result is added to the table. Repeat with other weights, and put the same
          weight on and take it off several times to see how well the scale repeats.
        </p>
      </div>

      <div class="col-md-12">
        <BsInputRadio
          v-model="testScale"
          :options="scaleOptions"
          label="Scale to test"
          width=""
          :disabled="busy"
        ></BsInputRadio>
      </div>

      <div class="col-md-12">
        <BsInputNumber
          v-model="testWeight"
          width="5"
          label="Weight on the scale"
          min="0"
          max="25"
          step=".01"
          :unit="config.weight_unit"
          :disabled="busy"
        />
      </div>

      <div class="row gy-2">
        <div class="col-md-12">
          <button
            @click="measure()"
            type="button"
            class="btn btn-secondary"
            :disabled="busy || !connectedScales.length"
          >
            Measure</button
          >&nbsp;
          <button
            @click="results = []"
            type="button"
            class="btn btn-secondary"
            :disabled="busy || !results.length"
          >
            Clear results
          </button>
        </div>
      </div>
      <p></p>

      <div class="col-md-12" v-if="results.length">
        <table class="table table-sm">
          <thead>
            <tr>
              <th>#</th>
              <th>Scale</th>
              <th>Expected ({{ config.weight_unit }})</th>
              <th>Measured ({{ config.weight_unit }})</th>
              <th>Deviation</th>
              <th>Result</th>
            </tr>
          </thead>
          <tbody>
            <tr v-for="(r, i) in results" :key="i">
              <td>{{ i + 1 }}</td>
              <td>{{ r.scale + 1 }}</td>
              <td>{{ toDisplay(r.expectedKg).toFixed(3) }}</td>
              <td>{{ toDisplay(r.measuredKg).toFixed(3) }}</td>
              <td>
                {{ toDisplay(r.deviationKg).toFixed(3) }} {{ config.weight_unit }}
                <span v-if="r.deviationPct !== null">({{ r.deviationPct.toFixed(1) }} %)</span>
              </td>
              <td>
                <span :class="statusClass(r.status)">{{ statusText(r.status) }}</span>
              </td>
            </tr>
          </tbody>
        </table>
      </div>
    </div>
  </div>
</template>

<script setup>
import { computed, onMounted, onUnmounted, ref } from 'vue'
import { weightKgToLbs, weightLbsToKg, evaluateCheck, canZero, ZERO_MAX_KG } from '@/modules/utils'
import { readSettledWeight } from '@/modules/scaleMeasure'
import { global, config } from '@/modules/pinia'
import { sharedHttpClient as http, logError } from '@mp-se/espframework-ui-components'

const POLL_INTERVAL_MS = 2000
const ZERO_TIMEOUT_MS = 30000

const scales = ref([])
const busy = ref(false)
const testScale = ref(0)
const testWeight = ref(1)
const results = ref([])
const timer = ref(null)

const connectedScales = computed(() => scales.value.filter((s) => s.connected))

const scaleOptions = computed(() =>
  connectedScales.value.map((s) => ({ label: 'Scale ' + (s.index + 1), value: s.index }))
)

function toDisplay(kg) {
  return config.isWeightKg ? kg : weightKgToLbs(kg)
}

function statusClass(status) {
  if (status === 'ok') return 'badge text-bg-success'
  if (status === 'warn') return 'badge text-bg-warning'
  return 'badge text-bg-danger'
}

function statusText(status) {
  if (status === 'ok') return 'OK'
  if (status === 'warn') return 'Check'
  return 'Fail'
}

// The live view is polled quietly: it must not use global.disabled, which would
// block navigation and flicker every button on the page.
async function refresh() {
  if (busy.value) return
  try {
    const json = await http.getJson('api/scale')
    scales.value = json.scales || []
  } catch (e) {
    logError('DeviceScaleTestView.refresh()', e)
  }
}

async function zero(index) {
  global.clearMessages()
  busy.value = true

  try {
    await http.postJson('api/scale/zero', { scale_index: index })

    const deadline = Date.now() + ZERO_TIMEOUT_MS
    while (true) {
      const json = await http.getJson('api/scale')
      scales.value = json.scales || []
      if (!json.scale_busy) {
        global.messageSuccess = 'Scale ' + (index + 1) + ' zeroed, the calibration was kept'
        break
      }
      if (Date.now() > deadline) {
        global.messageError = 'Timed out waiting for the scale to finish. Please try again.'
        break
      }
      await new Promise((r) => setTimeout(r, 1000))
    }
  } catch (e) {
    logError('DeviceScaleTestView.zero()', e)
    global.messageError = e.message || e
  }

  busy.value = false
}

async function measure() {
  global.clearMessages()

  if (!(testWeight.value >= 0)) {
    global.messageError = 'The weight must be 0 (empty scale) or larger'
    return
  }

  const expectedKg = config.isWeightLbs ? weightLbsToKg(testWeight.value) : testWeight.value
  const index = testScale.value
  busy.value = true

  try {
    const measuredKg = await readSettledWeight(index)
    results.value.push({
      scale: index,
      expectedKg,
      measuredKg,
      ...evaluateCheck(expectedKg, measuredKg)
    })
  } catch (e) {
    logError('DeviceScaleTestView.measure()', e)
    global.messageError = e.message || e
  }

  busy.value = false
}

onMounted(async () => {
  await refresh()
  const first = connectedScales.value[0]
  if (first && !connectedScales.value.some((s) => s.index === testScale.value)) {
    testScale.value = first.index
  }
  timer.value = setInterval(refresh, POLL_INTERVAL_MS)
})

onUnmounted(() => {
  clearInterval(timer.value)
})
</script>
