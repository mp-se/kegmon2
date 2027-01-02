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
  <div class="row">
    <div class="col-md-12">
      <p>
        Enter up to three reference weights. The scale is measured empty and with every combination
        of them, up and down again. The scale does not need to be in the Stable state.
      </p>
    </div>

    <div class="col-md-12" v-if="!sweep">
      <BsInputNumber
        v-for="(w, i) in refWeights"
        :key="i"
        v-model="refWeights[i]"
        width="5"
        :label="'Reference weight ' + (i + 1)"
        min="0"
        max="25"
        step=".01"
        :unit="config.weight_unit"
        :disabled="busy"
      />
      <BsInputSwitch
        v-model="includeDescending"
        label="Also measure going down again (shows hysteresis)"
        :disabled="busy"
      />
      <button @click="startSweep()" type="button" class="btn btn-secondary" :disabled="busy">
        Start sweep
      </button>
    </div>

    <div class="col-md-12" v-else>
      <p>
        <b>Step {{ sweep.pos + 1 }} of {{ sweep.plan.length }}</b> -
        <span v-if="sweepStep.kg === 0">Remove everything from the scale</span>
        <span v-else
          >Put <b>{{ sweepStep.label }}</b> ({{ toDisplay(sweepStep.kg).toFixed(2) }}
          {{ config.weight_unit }}) on the scale</span
        >
        and press Measure.
      </p>
      <button @click="measure()" type="button" class="btn btn-secondary" :disabled="busy">
        Measure</button
      >&nbsp;
      <button @click="stopSweep()" type="button" class="btn btn-secondary" :disabled="busy">
        Stop sweep
      </button>
    </div>
    <p></p>

    <div class="col-md-12" v-if="fit">
      <p class="h5">Result</p>
      <p>
        <span :class="statusClass(linearity)">{{ statusText(linearity) }}</span>
        Gain error <b>{{ ((fit.slope - 1) * 100).toFixed(2) }} %</b>, zero offset
        <b>{{ toDisplay(fit.intercept).toFixed(3) }} {{ config.weight_unit }}</b
        >, largest distance from the line
        <b>{{ toDisplay(fit.maxResidual).toFixed(3) }} {{ config.weight_unit }}</b>
        ({{ ((fit.maxResidual / fit.maxX) * 100).toFixed(2) }} % of the heaviest load).
      </p>
      <p>{{ summary }}</p>
      <canvas ref="chartCanvas" style="max-height: 320px"></canvas>
      <p class="small text-muted">
        The graph shows the reading minus the true weight. A flat line at zero is a perfect scale, a
        slope is the gain error, a bend is non-linearity and a gap between going up and going down
        is hysteresis.
      </p>
    </div>

    <div class="col-md-12" v-if="rows.length">
      <p>
        <button @click="copyResults()" type="button" class="btn btn-secondary" :disabled="busy">
          Copy results
        </button>
      </p>
      <table class="table table-sm">
        <thead>
          <tr>
            <th>#</th>
            <th>Load</th>
            <th>Expected ({{ config.weight_unit }})</th>
            <th>Measured ({{ config.weight_unit }})</th>
            <th>Deviation</th>
            <th>From line</th>
            <th>Result</th>
          </tr>
        </thead>
        <tbody>
          <tr v-for="(r, i) in rows" :key="i">
            <td>{{ i + 1 }}</td>
            <td>{{ r.label }}</td>
            <td>{{ toDisplay(r.expectedKg).toFixed(3) }}</td>
            <td>{{ toDisplay(r.measuredKg).toFixed(3) }}</td>
            <td>
              {{ toDisplay(r.deviationKg).toFixed(3) }} {{ config.weight_unit }}
              <span v-if="r.deviationPct !== null">({{ r.deviationPct.toFixed(1) }} %)</span>
            </td>
            <td>
              <span v-if="r.residualKg !== null">{{ toDisplay(r.residualKg).toFixed(3) }}</span>
            </td>
            <td>
              <span :class="statusClass(r.status)">{{ statusText(r.status) }}</span>
            </td>
          </tr>
        </tbody>
      </table>
    </div>
  </div>
</template>

<script setup>
import { computed, nextTick, onUnmounted, ref, watch } from 'vue'
import {
  Chart as ChartJS,
  ScatterController,
  LinearScale,
  PointElement,
  LineElement,
  Title,
  Tooltip,
  Legend
} from 'chart.js'
import {
  weightKgToLbs,
  weightLbsToKg,
  evaluateCheck,
  weightCombinations,
  linearFit,
  evaluateLinearity,
  deviationSeries,
  sweepReport
} from '@/modules/utils'
import { readSettledWeight } from '@/modules/scaleMeasure'
import { copyText } from '@/modules/clipboard'
import { global, config } from '@/modules/pinia'
import { sharedHttpClient as http, logError } from '@mp-se/espframework-ui-components'

ChartJS.register(ScatterController, LinearScale, PointElement, LineElement, Title, Tooltip, Legend)

const props = defineProps({
  // Index of the scale being calibrated
  scale: { type: Number, required: true },
  // Reference weights to start from, in the display unit (e.g. the calibration weight)
  initialWeights: { type: Array, default: () => [] }
})

// True while a measurement runs, so the page can lock its own buttons
const busy = defineModel('busy', { type: Boolean, default: false })

const refWeights = ref([0, 1, 2].map((i) => Number(props.initialWeights[i] || 0)))
const includeDescending = ref(true)
const sweep = ref(null) // { plan: [{ label, kg }], pos }
const results = ref([])

const sweepStep = computed(() => (sweep.value ? sweep.value.plan[sweep.value.pos] : null))

// Straight line through the measurements
const fit = computed(() =>
  linearFit(results.value.map((r) => ({ x: r.expectedKg, y: r.measuredKg })))
)
const linearity = computed(() => (fit.value ? evaluateLinearity(fit.value) : null))

const rows = computed(() =>
  results.value.map((r, i) => ({
    ...r,
    residualKg: fit.value ? fit.value.residuals[i] : null
  }))
)

const summary = computed(() => {
  if (!fit.value) return ''
  const gain = Math.abs(fit.value.slope - 1) * 100
  if (linearity.value === 'ok' && gain <= 1)
    return 'The scale follows a straight line and the calibration factor is good.'
  if (linearity.value === 'ok')
    return 'The scale is linear, but the gain error is large enough that a new calibration may help.'
  return (
    'The readings do not follow a straight line. That is not something a new calibration ' +
    'can fix, it points to the load cell, wiring or mechanics.'
  )
})

const chartCanvas = ref(null)
let chart = null

// Deviation is shown in grams (ounces for pounds) so it is readable
const devUnit = computed(() => (config.isWeightKg ? 'g' : 'oz'))
const devFactor = computed(() => (config.isWeightKg ? 1000 : weightKgToLbs(1) * 16))

const chartData = computed(() => {
  if (!fit.value) return null

  const s = deviationSeries(
    results.value.map((r) => ({ x: r.expectedKg, y: r.measuredKg })),
    fit.value
  )
  const conv = (arr) => arr.map((p) => ({ x: toDisplay(p.x), y: p.y * devFactor.value }))

  const datasets = [
    { label: 'Going up', data: conv(s.up), backgroundColor: '#0d6efd', pointRadius: 5 }
  ]
  if (s.down.length) {
    datasets.push({
      label: 'Going down',
      data: conv(s.down),
      backgroundColor: '#fd7e14',
      pointRadius: 5
    })
  }
  datasets.push({
    label: 'Fitted line',
    data: conv(s.line),
    showLine: true,
    borderColor: '#6c757d',
    borderDash: [6, 4],
    pointRadius: 0
  })
  return { datasets }
})

function destroyChart() {
  if (chart) {
    chart.destroy()
    chart = null
  }
}

function drawChart() {
  const canvas = chartCanvas.value
  if (!chartData.value || !canvas) {
    destroyChart()
    return
  }

  if (chart) {
    chart.data = chartData.value
    chart.update()
    return
  }

  const ctx = canvas.getContext ? canvas.getContext('2d') : null
  if (!ctx) return

  chart = new ChartJS(ctx, {
    type: 'scatter',
    data: chartData.value,
    options: {
      responsive: true,
      maintainAspectRatio: true,
      plugins: { legend: { display: true, position: 'top' } },
      scales: {
        x: { title: { display: true, text: `Weight (${config.weight_unit})` } },
        y: { title: { display: true, text: `Reading minus true weight (${devUnit.value})` } }
      }
    }
  })
}

// The canvas only exists while there is a fit, so draw after the DOM is updated
watch(chartData, async () => {
  await nextTick()
  drawChart()
})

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

function startSweep() {
  global.clearMessages()
  const kg = refWeights.value
    .map((w) => (config.isWeightLbs ? weightLbsToKg(w) : Number(w)))
    .filter((w) => w > 0)

  if (kg.length < 2) {
    global.messageError = 'Enter at least two reference weights larger than 0'
    return
  }

  const up = weightCombinations(kg).map((c) => ({
    kg: c.kg,
    label: c.parts
      .slice()
      .sort((a, b) => b - a)
      .map((p) => toDisplay(p).toFixed(2))
      .join(' + ')
  }))
  const down = includeDescending.value ? up.slice(0, -1).reverse() : []
  const empty = { kg: 0, label: 'Empty' }

  results.value = []
  sweep.value = { plan: [empty, ...up, ...down, empty], pos: 0 }
}

function stopSweep() {
  sweep.value = null
}

async function measure() {
  global.clearMessages()

  const step = sweepStep.value
  if (!step) return

  busy.value = true

  try {
    const measuredKg = await readSettledWeight(props.scale)
    results.value.push({
      label: step.label,
      expectedKg: step.kg,
      measuredKg,
      ...evaluateCheck(step.kg, measuredKg)
    })

    sweep.value.pos++
    if (sweep.value.pos >= sweep.value.plan.length) {
      sweep.value = null
      global.messageSuccess = 'The sweep is finished'
    }
  } catch (e) {
    logError('LinearitySweep.measure()', e)
    global.messageError = e.message || e
  }

  busy.value = false
}

// Puts the result on the clipboard together with the sample rate and calibration
// of the scale, which are what makes two runs comparable.
async function copyResults() {
  global.clearMessages()

  let info = null
  try {
    const json = await http.getJson('api/scale')
    info = json.scales[props.scale] || null
  } catch (e) {
    logError('LinearitySweep.copyResults()', e)
  }

  const text = sweepReport({
    scale: props.scale,
    when: new Date(),
    info,
    rows: rows.value,
    fit: fit.value,
    linearity: linearity.value
  })

  if (await copyText(text)) global.messageSuccess = 'The results were copied to the clipboard'
  else global.messageError = 'Could not copy to the clipboard'
}

onUnmounted(() => {
  destroyChart()
})
</script>
