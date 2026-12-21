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

import { sharedHttpClient as http } from '@mp-se/espframework-ui-components'
import { settledMean } from '@/modules/utils'

// At 10 SPS a scale is only read every 1-3 s when several are connected, and the
// filter needs time after the load changes, so give it room.
const MEASURE_TIMEOUT_MS = 120000
const MEASURE_INTERVAL_MS = 1000

// Reads the live filtered weight (kg) of one scale until it has stayed within a
// narrow band, so it also works when the scale is empty (the state machine is
// then not Stable). Throws if the weight does not settle or is not reported.
//
// The device only updates the weight when a scale has been read, which at 10 SPS
// is slower than we poll. A value identical to the previous one is the same
// reading again, not a new one, so it is not counted towards "settled".
export async function readSettledWeight(scaleIndex) {
  const samples = []
  let last
  const deadline = Date.now() + MEASURE_TIMEOUT_MS
  while (true) {
    const json = await http.getJson('api/scale')
    const w = json.scales[scaleIndex] ? json.scales[scaleIndex].weight : undefined

    if (typeof w !== 'number') {
      throw new Error(
        'The device did not report a live weight. Update the firmware to use the verification.'
      )
    }

    if (w !== last) {
      samples.push(w)
      last = w
    }
    const mean = settledMean(samples)
    if (mean !== null) return mean

    if (Date.now() > deadline) {
      throw new Error('The weight did not settle. Make sure nothing touches the scale.')
    }

    await new Promise((r) => setTimeout(r, MEASURE_INTERVAL_MS))
  }
}
