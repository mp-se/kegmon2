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
