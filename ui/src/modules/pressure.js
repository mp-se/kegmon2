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

const unitLabels = { kpa: 'kPa', bar: 'bar', psi: 'PSI' }

// Text for a pressure reading, e.g. "82.0 kPa". Bar gets two decimals, the
// others one. Without a reading ("No reading") the sensor is present but did
// not deliver a value.
export function formatPressure(value, unit) {
  if (value === null || value === undefined || value === '') return 'No reading'

  const label = unitLabels[unit] ?? unit
  const decimals = unit === 'bar' ? 2 : 1
  return `${Number(value).toFixed(decimals)} ${label}`.trim()
}
