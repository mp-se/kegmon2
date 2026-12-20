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
    <p class="h2">Device - Calibration</p>
    <hr />

    <div class="row">
      <div class="col-md-12">
        <p class="h3">Step 1 - Select scale</p>
      </div>
      <div class="col-md-12">
        <BsInputRadio
          v-model="scale"
          :options="scaleOptions"
          label="Select which scale to calibrate"
          width=""
          :disabled="global.disabled || state > 1"
        ></BsInputRadio>
      </div>
      <div class="row gy-2" v-if="state == 1">
        <div class="col-md-2">
          <button
            @click="step1()"
            type="button"
            class="btn btn-secondary"
            :disabled="global.disabled"
          >
            Select scale
          </button>
        </div>
      </div>
      <p></p>
    </div>

    <div class="row" v-if="state > 1">
      <hr />
      <div class="col-md-12">
        <p class="h3">Step 2 - Tare scale</p>
      </div>
      <div class="col-md-12">
        <p>
          Remove any object from the scale and press the tare button to reset it to zero. This
          erases the calibration, so a new calibration weight is needed in the next step. To only
          move the zero point of a calibrated scale, use the Zero button on the Scale test page.
        </p>
      </div>
      <div class="row gy-2" v-if="state == 2">
        <div class="col-md-12">
          <button
            @click="step2()"
            type="button"
            class="btn btn-secondary"
            :disabled="global.disabled"
          >
            Tare scale</button
          >&nbsp;

          <button
            @click="back()"
            type="button"
            class="btn btn-secondary"
            :disabled="global.disabled"
          >
            Back
          </button>
        </div>
      </div>
      <p></p>
    </div>

    <div class="row" v-if="state > 2">
      <hr />
      <div class="col-md-12">
        <p class="h3">Step 3 - Calibrate scale</p>
      </div>
      <div class="col-md-12">
        <p>
          Place a known weight on the scale and press the factor button. The scale will calculate a
          factor and complete calibration. Use any known weight.
        </p>
      </div>

      <div class="col-md-12">
        <BsInputNumber
          v-model="weight"
          width="5"
          label="Calibration weight"
          min="0"
          max="25"
          step=".01"
          :unit="config.weight_unit"
          :disabled="global.disabled || state != 3"
        />
      </div>

      <div class="row gy-2" v-if="state == 3">
        <div class="col-md-12">
          <button
            @click="step3()"
            type="button"
            class="btn btn-secondary"
            :disabled="global.disabled"
          >
            Calculate factor</button
          >&nbsp;

          <button
            @click="back()"
            type="button"
            class="btn btn-secondary"
            :disabled="global.disabled"
          >
            Back
          </button>
        </div>
        <p></p>
      </div>
    </div>

    <div class="row" v-if="state > 3">
      <hr />
      <div class="col-md-12">
        <p class="h3">Step 4 - Validate</p>
      </div>
      <div class="col-md-12">
        <p>
          The entered weight was <b>{{ new Number(weight).toFixed(2) }}</b> and the measured weight
          after calibration was <b>{{ new Number(scaleStatus.weight).toFixed(2) }}</b> (Deviation:
          <b>{{ new Number(((scaleStatus.weight - weight) / weight) * 100).toFixed(0) }}</b> %), if
          you want to change then use the back button.
        </p>
      </div>

      <div class="row gy-2" v-if="state == 4">
        <div class="col-md-12">
          <button
            @click="goVerify()"
            type="button"
            class="btn btn-secondary"
            :disabled="global.disabled"
          >
            Next: verify the scale</button
          >&nbsp;

          <button
            @click="back()"
            type="button"
            class="btn btn-secondary"
            :disabled="global.disabled"
          >
            Back</button
          >&nbsp;

          <button
            @click="begin()"
            type="button"
            class="btn btn-secondary"
            :disabled="global.disabled"
          >
            Start over
          </button>
        </div>
      </div>
    </div>

    <div class="row" v-if="state > 4">
      <hr />
      <div class="col-md-12">
        <p class="h3">Step 5 - Verify the scale (optional)</p>
        <p>
          The weight in step 4 only checks the point the scale was calibrated at. Verify with a
          second known weight and with the scale empty to see if the zero point and the scale factor
          hold. The scale does not need to be in the Stable state.
        </p>
        <p v-if="verifyStep == 1">
          <b>1/3</b> - Remove everything from the scale and press Measure. The scale should read
          zero.
        </p>
        <p v-if="verifyStep == 2">
          <b>2/3</b> - Place a different known weight on the scale, enter it below and press
          Measure.
        </p>
        <p v-if="verifyStep == 3">
          <b>3/3</b> - Remove the weight again and press Measure. The scale should be back at zero.
        </p>
      </div>

      <div class="col-md-12" v-if="verifyStep == 2">
        <BsInputNumber
          v-model="verifyWeight"
          width="5"
          label="Verification weight"
          min="0"
          max="25"
          step=".01"
          :unit="config.weight_unit"
          :disabled="global.disabled"
        />
      </div>

      <div class="row gy-2" v-if="verifyStep < 4">
        <div class="col-md-12">
          <button
            @click="measure()"
            type="button"
            class="btn btn-secondary"
            :disabled="global.disabled"
          >
            Measure
          </button>
        </div>
      </div>

      <div class="col-md-12" v-if="verifyResults.length">
        <table class="table table-sm">
          <thead>
            <tr>
              <th>Check</th>
              <th>Expected ({{ config.weight_unit }})</th>
              <th>Measured ({{ config.weight_unit }})</th>
              <th>Deviation</th>
              <th>Result</th>
            </tr>
          </thead>
          <tbody>
            <tr v-for="r in verifyResults" :key="r.label">
              <td>{{ r.label }}</td>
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
        <p v-if="verifyStep == 4">{{ verifySummary }}</p>
      </div>

      <div class="row gy-2">
        <div class="col-md-12">
          <button
            @click="back()"
            type="button"
            class="btn btn-secondary"
            :disabled="global.disabled"
          >
            Back</button
          >&nbsp;

          <button
            @click="begin()"
            type="button"
            class="btn btn-secondary"
            :disabled="global.disabled"
          >
            Start over
          </button>
        </div>
      </div>
    </div>

    <div class="row p-3">
      <div class="col-md-12">
        <p></p>
      </div>

      <div :class="getClass()">Offset: {{ scaleStatus.offset }}</div>
      <div :class="getClass()">Factor: {{ scaleStatus.factor }}</div>
      <div :class="getClass()">Raw: {{ scaleStatus.raw }}</div>
      <div :class="getClass()">Weight: {{ scaleStatus.weightString }}</div>
    </div>
  </div>
</template>

<script setup>
import { onBeforeMount, ref, computed } from 'vue'
import { weightKgToLbs, weightLbsToKg, evaluateCheck } from '@/modules/utils'
import { readSettledWeight } from '@/modules/scaleMeasure'
import { global, config } from '@/modules/pinia'
import {
  sharedHttpClient as http,
  logDebug,
  logError,
  logInfo
} from '@mp-se/espframework-ui-components'

const POLL_TIMEOUT_MS = 30000
const state = ref(1)
const scale = ref(0)
const weight = ref(0)
// Verification after calibration: 0 = not started, 1 = empty scale, 2 = known
// weight, 3 = empty again, 4 = done.
const verifyStep = ref(0)
const verifyWeight = ref(1)
const verifyResults = ref([])
const scaleStatus = ref({
  offset: 0,
  factor: 0,
  weight: 0,
  weightString: '',
  raw: 0
})

const scaleOptions = ref([
  { label: 'Scale 1', value: 0 },
  { label: 'Scale 2', value: 1 },
  { label: 'Scale 3', value: 2 },
  { label: 'Scale 4', value: 3 }
])

function getClass() {
  if (config.dark_mode) return 'col-md-3 p-3 border bg-dark text-white'
  return 'col-md-3 p-3 border bg-light'
}

function goVerify() {
  global.clearMessages()
  resetVerify()
  verifyStep.value = 1
  state.value = 5
}

function resetVerify() {
  verifyStep.value = 0
  verifyResults.value = []
}

function back() {
  global.clearMessages()
  resetVerify()
  state.value = state.value - 1
}

function resetScaleStatus() {
  scaleStatus.value = { offset: 0, factor: 0, weight: 0, weightString: '', raw: 0 }
}

function begin() {
  global.clearMessages()
  resetVerify()
  resetScaleStatus()
  state.value = 1
}

function step1() {
  global.clearMessages()
  resetScaleStatus() // don't show values left over from a previously selected scale
  state.value = 2
}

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

const verifySummary = computed(() => {
  const worst = verifyResults.value.some((r) => r.status === 'fail')
    ? 'fail'
    : verifyResults.value.some((r) => r.status === 'warn')
      ? 'warn'
      : 'ok'
  if (worst === 'ok') return 'The scale reads correctly at zero and at the verification weight.'
  if (worst === 'warn') return 'The scale is close but outside the tight limit. Repeat the check.'
  return (
    'The scale does not read correctly. A zero point that has moved needs a new tare and ' +
    'calibration. A deviation that differs between the weights, or between putting the weight ' +
    'on and taking it off, points to the load cell, wiring or mechanics.'
  )
})

function saveScaleValues(json) {
  const scaleData = json.scales[scale.value]

  if (scaleData) {
    logDebug('DeviceCalibrationView.saveScaleValues()', scaleData)

    scaleStatus.value.offset = scaleData.scale_offset
    scaleStatus.value.factor = scaleData.scale_factor
    scaleStatus.value.raw = scaleData.scale_raw
    scaleStatus.value.weight = scaleData.stable_weight

    scaleStatus.value.weightString =
      new Number(
        config.isWeightKg ? scaleStatus.value.weight : weightKgToLbs(scaleStatus.value.weight)
      ).toFixed(3) +
      ' ' +
      config.weight_unit
  }
}

// Schedules an operation on the selected scale and waits until the device is no
// longer busy. Returns true when it completed.
async function runScaleOperation(url, successMessage) {
  global.disabled = true
  global.clearMessages()

  try {
    logDebug('DeviceCalibrationView.runScaleOperation()', url)
    await http.postJson(url, { scale_index: scale.value })

    // Poll until scale_busy is false
    const deadline = Date.now() + POLL_TIMEOUT_MS
    while (true) {
      logDebug('DeviceCalibrationView.runScaleOperation()', 'Checking scale status')
      const json = await http.getJson('api/scale')
      logInfo('DeviceCalibrationView.runScaleOperation()', json)

      saveScaleValues(json)

      if (!json.scale_busy) {
        global.messageSuccess = successMessage
        global.disabled = false
        return true
      }

      if (Date.now() > deadline) {
        global.messageError = 'Timed out waiting for the scale to finish. Please try again.'
        global.disabled = false
        return false
      }

      // wait 2s before next poll
      await new Promise((r) => setTimeout(r, 2000))
    }
  } catch (e) {
    logError('DeviceCalibrationView.runScaleOperation()', e)
    global.messageError = e.message || e
    global.disabled = false
    return false
  }
}

async function step2() {
  if (await runScaleOperation('api/scale/tare', 'Scale tare completed')) state.value = 3
}

async function step3() {
  global.clearMessages()

  if (weight.value == 0) {
    global.messageError = 'You need to supply a weight larger than 0 (zero)'
    return
  }

  global.disabled = true

  try {
    logDebug('DeviceCalibrationView.step3()', 'Sending factor request')
    const weightKg = config.isWeightLbs ? weightLbsToKg(weight.value) : weight.value
    logInfo('DeviceCalibrationView.step3()', { scale_index: scale.value, weight: weightKg })
    await http.postJson('api/scale/factor', { scale_index: scale.value, weight: weightKg })

    // Poll until the scale is idle and Stable. Give up after a deadline so a
    // bad calibration (e.g. InvalidWeight) can't leave the wizard hanging.
    const deadline = Date.now() + POLL_TIMEOUT_MS
    while (true) {
      logDebug('DeviceCalibrationView.step3()', 'Checking scale status')
      const json = await http.getJson('api/scale')
      logInfo('DeviceCalibrationView.step3()', json)

      const scaleState = json.scales[scale.value].state

      if (!json.scale_busy && scaleState === 'Stable') {
        global.messageSuccess = 'Scale factor calculation completed'
        state.value = 4
        global.disabled = false
        saveScaleValues(json)
        break
      }

      if (Date.now() > deadline) {
        saveScaleValues(json)
        global.messageError =
          `Calibration did not result in a stable scale (state: ${scaleState}). ` +
          'Make sure the scale was empty when taring, the weight is placed on the scale ' +
          'before continuing, and check the load cell wiring. Then start over.'
        global.disabled = false
        break
      }

      // wait 2s before next poll
      await new Promise((r) => setTimeout(r, 2000))
    }
  } catch (e) {
    logError('DeviceCalibrationView.step3()', e)
    global.messageError = e.message || e
    global.disabled = false
  }
}

async function measure() {
  global.clearMessages()

  const step = verifyStep.value
  let expectedKg = 0
  let label = 'Empty scale'

  if (step === 2) {
    if (!(verifyWeight.value > 0)) {
      global.messageError = 'You need to supply a weight larger than 0 (zero)'
      return
    }
    expectedKg = config.isWeightLbs ? weightLbsToKg(verifyWeight.value) : verifyWeight.value
    label = 'Known weight'
  } else if (step === 3) {
    label = 'Empty again'
  }

  global.disabled = true

  try {
    const measuredKg = await readSettledWeight(scale.value)
    verifyResults.value.push({
      label,
      expectedKg,
      measuredKg,
      ...evaluateCheck(expectedKg, measuredKg)
    })
    verifyStep.value = step + 1
  } catch (e) {
    logError('DeviceCalibrationView.measure()', e)
    global.messageError = e.message || e
  }

  global.disabled = false
}

onBeforeMount(() => {
  state.value = 1
})
</script>
