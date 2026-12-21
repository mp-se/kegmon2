/*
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
 */

export function weightKgToLbs(w) {
  return w * 2.2046226218
}

export function weightLbsToKg(w) {
  return w / 2.2046226218
}

export function volumeCLtoUSOZ(cl) {
  // centiliter to US fluid ounces
  // 1 cl = 0.338140225 US fl oz
  return cl * 0.338140225
}

export function volumeCLtoUKOZ(cl) {
  // centiliter to UK (imperial) fluid ounces
  // 1 cl = 0.351195720 UK fl oz
  return cl * 0.35119572
}

// --- Calibration check -------------------------------------------------------

// A reading is settled when the last SETTLE_SAMPLES readings stay within a band.
export const SETTLE_SAMPLES = 8
export const SETTLE_BAND_KG = 0.01

// Mean of the last `count` samples if they are all within `band` of each other,
// otherwise null (the weight is still moving).
export function settledMean(samples, count = SETTLE_SAMPLES, band = SETTLE_BAND_KG) {
  if (samples.length < count) return null
  const w = samples.slice(-count)
  if (Math.max(...w) - Math.min(...w) > band) return null
  return w.reduce((a, b) => a + b, 0) / w.length
}

// Compare a measured weight with the expected one. Empty scale (expected 0):
// within 0.02 kg is ok, 0.05 kg is a warning. Known weight: within 1 % is ok,
// 3 % a warning, with a floor of 10 g / 30 g so small weights are not judged
// on a few grams of noise.
export function evaluateCheck(expectedKg, measuredKg) {
  const deviationKg = measuredKg - expectedKg
  const abs = Math.abs(deviationKg)
  const isZero = expectedKg === 0
  const okLimit = isZero ? 0.02 : Math.max(0.01 * expectedKg, 0.01)
  const warnLimit = isZero ? 0.05 : Math.max(0.03 * expectedKg, 0.03)
  const status = abs <= okLimit ? 'ok' : abs <= warnLimit ? 'warn' : 'fail'
  const deviationPct = isZero ? null : (deviationKg / expectedKg) * 100
  return { deviationKg, deviationPct, status }
}

// Zeroing assumes an empty scale. A keg on it would be zeroed away, so only
// allow it for a weight close to zero.
export const ZERO_MAX_KG = 1

export function canZero(weightKg) {
  return typeof weightKg === 'number' && Math.abs(weightKg) <= ZERO_MAX_KG
}

// --- Linearity ---------------------------------------------------------------

// All distinct sums of the given weights (kg), lightest first. Each entry keeps
// the weights it is made of so the user knows what to put on the scale.
export function weightCombinations(weightsKg) {
  const n = weightsKg.length
  const seen = new Map()
  for (let mask = 1; mask < 1 << n; mask++) {
    const parts = []
    let sum = 0
    for (let i = 0; i < n; i++) {
      if (mask & (1 << i)) {
        parts.push(weightsKg[i])
        sum += weightsKg[i]
      }
    }
    const key = Math.round(sum * 1000)
    if (!seen.has(key)) seen.set(key, { kg: sum, parts })
  }
  return [...seen.values()].sort((a, b) => a.kg - b.kg)
}

// Least squares line measured = intercept + slope * expected. Needs at least
// three distinct expected weights, otherwise there is nothing to say about
// linearity. residuals[i] is how far point i is from the line (kg).
export function linearFit(points) {
  const distinct = new Set(points.map((p) => Math.round(p.x * 1000)))
  if (distinct.size < 3) return null

  const n = points.length
  const mx = points.reduce((a, p) => a + p.x, 0) / n
  const my = points.reduce((a, p) => a + p.y, 0) / n
  let sxx = 0
  let sxy = 0
  for (const p of points) {
    sxx += (p.x - mx) * (p.x - mx)
    sxy += (p.x - mx) * (p.y - my)
  }
  const slope = sxy / sxx
  const intercept = my - slope * mx
  const residuals = points.map((p) => p.y - (intercept + slope * p.x))
  return {
    n,
    slope,
    intercept,
    residuals,
    maxResidual: Math.max(...residuals.map(Math.abs)),
    maxX: Math.max(...points.map((p) => p.x))
  }
}

// How far the points may be from the line: 0.1 % of the heaviest weight is ok,
// 0.3 % a warning, with a floor of 10 g / 30 g.
export function evaluateLinearity(fit) {
  const okLimit = Math.max(0.001 * fit.maxX, 0.01)
  const warnLimit = Math.max(0.003 * fit.maxX, 0.03)
  return fit.maxResidual <= okLimit ? 'ok' : fit.maxResidual <= warnLimit ? 'warn' : 'fail'
}

// Splits measurements (kg, in the order they were taken) into the points taken
// while the load went up and while it went down, as reading minus true weight,
// plus the fitted line in the same terms. A flat graph is a good scale; a
// slope is the gain error, a bend is non-linearity and a gap between up and
// down is hysteresis.
export function deviationSeries(points, fit) {
  const up = []
  const down = []
  let dir = 'up'
  let prevX = null
  for (const p of points) {
    if (prevX !== null) {
      if (p.x > prevX + 1e-9) dir = 'up'
      else if (p.x < prevX - 1e-9) dir = 'down'
    }
    prevX = p.x
    ;(dir === 'up' ? up : down).push({ x: p.x, y: p.y - p.x })
  }
  const lineAt = (x) => ({ x, y: fit.intercept + (fit.slope - 1) * x })
  return { up, down, line: [lineAt(0), lineAt(fit.maxX)] }
}

// A text version of a sweep, in the same layout as spec/SCALE_TEST_RESULTS.md so
// it can be pasted straight into that file. Always kg and g, whatever unit the UI
// shows, so runs can be compared. `info` is the scale entry from api/scale (may
// be null), `when` a Date.
export function sweepReport({ scale, when, info, rows, fit, linearity }) {
  const p2 = (n) => String(n).padStart(2, '0')
  const date =
    `${when.getFullYear()}-${p2(when.getMonth() + 1)}-${p2(when.getDate())} ` +
    `${p2(when.getHours())}:${p2(when.getMinutes())}`
  const g = (kg) => Math.round(kg * 1000)
  const signed = (n) => (n > 0 ? '+' : '') + n
  const word = { ok: 'OK', warn: 'Check', fail: 'Fail' }

  const lines = [`Scale test, scale ${scale + 1}, ${date}`]

  if (info) {
    const parts = []
    if (info.sampling_rate) parts.push(`${info.sampling_rate} SPS`)
    if (info.scale_factor !== undefined) parts.push(`factor ${info.scale_factor}`)
    if (info.scale_offset !== undefined) parts.push(`offset ${info.scale_offset}`)
    if (parts.length) lines.push(`Sample rate and calibration: ${parts.join(', ')}`)
  }

  if (fit) {
    lines.push(
      `Gain error ${((fit.slope - 1) * 100).toFixed(2)} %, zero offset ` +
        `${signed(g(fit.intercept))} g, largest distance from line ${g(fit.maxResidual)} g ` +
        `(${((fit.maxResidual / fit.maxX) * 100).toFixed(2)} % of ${fit.maxX.toFixed(2)} kg), ` +
        `linearity ${word[linearity] || '-'}`
    )
  }

  lines.push('')
  lines.push('| # | Load | Expected kg | Measured kg | Deviation g | From line g | Result |')
  lines.push('|---|---|---|---|---|---|---|')
  rows.forEach((r, i) => {
    const fromLine =
      r.residualKg === null || r.residualKg === undefined ? '-' : signed(g(r.residualKg))
    lines.push(
      `| ${i + 1} | ${r.label} | ${r.expectedKg.toFixed(3)} | ${r.measuredKg.toFixed(3)} | ` +
        `${signed(g(r.deviationKg))} | ${fromLine} | ${word[r.status] || '-'} |`
    )
  })

  return lines.join('\n') + '\n'
}
