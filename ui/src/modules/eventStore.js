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

import { defineStore } from 'pinia'
import {
  sharedHttpClient as http,
  logDebug,
  logError,
  logInfo
} from '@mp-se/espframework-ui-components'
import { status } from '@/modules/pinia'

const MAX_EVENT_FILES = 4
const EVENT_COLUMNS = 25

export const useEventStore = defineStore('event', {
  state: () => {
    return {
      events: [],
      loading: false
    }
  },
  getters: {
    getFilteredEvents: (state) => (scaleFilter) => {
      if (scaleFilter === 'all') {
        return state.events
      }
      const scaleNum = parseInt(scaleFilter)
      return state.events.filter((event) => event.scale === scaleNum)
    }
  },
  actions: {
    async loadEvents() {
      logInfo('eventStore.loadEvents()', 'Fetching event files')

      // Check if SD card is mounted
      if (!status.sd_mounted) {
        logError('eventStore.loadEvents()', 'SD card not mounted')
        return false
      }

      this.loading = true
      try {
        const allEvents = []
        const filenames = [
          'data.csv',
          ...Array.from({ length: MAX_EVENT_FILES - 1 }, (_, i) => `data${i + 1}.csv`)
        ]

        // Try to load each file - process only those that exist
        for (const filename of filenames) {
          try {
            logInfo('eventStore.loadEvents()', `Fetching event file: ${filename}`)
            const resp = await http.request(`sd/${filename}`, { method: 'GET' })
            const csvText = await resp.text()
            const fileEvents = this._parseCsv(csvText)
            allEvents.push(...fileEvents)
            logDebug('eventStore.loadEvents()', `Loaded ${filename}: ${fileEvents.length} events`)
          } catch (err) {
            logDebug('eventStore.loadEvents()', `File not found: ${filename}`, err)
          }
        }

        // Sort events newest first. The timestamp is reconstructed from the RTC,
        // so ties are broken by boot counter and uptime.
        this.events = allEvents.sort(
          (a, b) =>
            new Date(b.timestamp) - new Date(a.timestamp) ||
            b.bootId - a.bootId ||
            b.uptimeMs - a.uptimeMs
        )

        logInfo('eventStore.loadEvents()', `Loaded ${this.events.length} events`)
        return true
      } catch (err) {
        logError('eventStore.loadEvents()', err)
        return false
      } finally {
        this.loading = false
      }
    },
    _parseCsv(csvText) {
      const lines = csvText.trim().split('\n')
      const events = []

      for (const line of lines) {
        if (!line.trim()) continue

        const cols = line.split(',')
        // Expect exactly EVENT_COLUMNS columns (see spec/EVENT_LOGGING_FORMAT.md);
        // rows written by older firmware have fewer columns and are skipped
        if (cols.length !== EVENT_COLUMNS) {
          logDebug(
            'eventStore._parseCsv()',
            `Skipping line with ${cols.length} columns (expected ${EVENT_COLUMNS}): ${line.substring(0, 50)}`
          )
          continue
        }

        const num = (v) => (v !== undefined && v !== '' ? parseFloat(v) : 0)
        const int = (v) => (v !== undefined && v !== '' ? parseInt(v) : 0)
        const reason = cols[18] ? cols[18].trim() : ''

        // Parse all columns, allowing empty strings for optional fields
        const event = {
          version: int(cols[0]) || 1,
          timestamp: cols[1].trim(),
          scale: int(cols[2]),
          eventType: cols[3].trim(),
          // Ordering across restarts
          bootId: int(cols[4]),
          uptimeMs: int(cols[5]),
          // Weight at the event, the baseline it is measured against and the change
          weight: num(cols[6]),
          baseline: num(cols[7]),
          delta: num(cols[8]),
          stableVolume: num(cols[9]),
          // Pour data
          prePourWeight: num(cols[10]),
          postPourWeight: num(cols[11]),
          pourWeight: num(cols[12]),
          pourVolume: num(cols[13]),
          // Timing and rate measurements
          durationMs: int(cols[14]),
          avgSlope: num(cols[15]),
          peakSlope: num(cols[16]),
          triggerSlope: num(cols[17]),
          // Why the event fired (decision code), e.g. SLOW_DECREASE
          reason,
          // Environment: scale temperature (null when no sensor) and unfiltered weight
          temperature: cols[19] !== '' ? parseFloat(cols[19]) : null,
          rawWeight: num(cols[20]),
          // Signal quality and error info
          signalQuality: int(cols[21]),
          variance: num(cols[22]),
          consecutiveErrors: int(cols[23]),
          // Collapsed repeats of this event (KEG_ABSENT_TIMEOUT periods, suppressed load cell events)
          repeatCount: int(cols[24])
        }
        // Names used by the views: stable level, previous/current weight, sensor error
        event.stableWeight = event.weight
        event.prevWeight = event.baseline
        event.currWeight = event.weight
        // Load cell events carry "<REASON>:<SENSOR_ERROR>"
        event.signalErrorReason = reason.includes(':') ? reason.split(':')[1] : ''

        // Only add valid events
        if (event.timestamp && event.eventType) {
          events.push(event)
        } else {
          logDebug('eventStore._parseCsv()', `Skipping invalid event: missing timestamp or type`)
        }
      }

      logDebug('eventStore._parseCsv()', `Parsed ${events.length} events from CSV`)
      return events
    }
  }
})
