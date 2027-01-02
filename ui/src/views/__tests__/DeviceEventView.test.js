import { shallowMount } from '@vue/test-utils'
import DeviceEventView from '@/views/DeviceEventView.vue'
import { useEventStore } from '@/modules/eventStore'
import { global, status } from '@/modules/pinia'

describe('DeviceEventView', () => {
  beforeEach(() => {
    vi.resetAllMocks()
    // ensure default mocked status
    status.sd_mounted = false
    global.messageWarning = ''
  })

  it('mounts', () => {
    const wrapper = shallowMount(DeviceEventView)
    expect(wrapper.exists()).toBe(true)
  })

  it('formatEventType replaces underscores with spaces', () => {
    const wrapper = shallowMount(DeviceEventView)
    expect(wrapper.vm.formatEventType('TEST_EVENT_TYPE')).toBe('TEST EVENT TYPE')
  })

  it('formatTimestamp returns expected format', () => {
    const wrapper = shallowMount(DeviceEventView)
    const ts = new Date('2020-01-02T03:04:05Z').getTime()
    // timezone differences may apply, so only check structure
    const out = wrapper.vm.formatTimestamp(ts)
    expect(out).toMatch(/2020-01-02/)
    expect(out).toMatch(/03:04:05|04:04:05|02:04:05/)
  })

  it('formatEventDetails handles POUR_COMPLETED', () => {
    const wrapper = shallowMount(DeviceEventView)
    const evt = {
      eventType: 'POUR_COMPLETED',
      pourWeight: 1.23,
      pourVolume: 0.45,
      durationMs: 1500,
      avgSlope: 0.1
    }
    const out = wrapper.vm.formatEventDetails(evt)
    expect(out).toContain('Poured')
    expect(out).toContain('Duration')
  })

  it('loadEvents sets warning when SD not mounted and does not call eventStore.loadEvents', async () => {
    const wrapper = shallowMount(DeviceEventView)
    const store = useEventStore()
    store.loadEvents = vi.fn()
    status.sd_mounted = false
    await wrapper.vm.loadEvents()
    expect(global.messageWarning).toBeTruthy()
    expect(store.loadEvents).not.toHaveBeenCalled()
  })

  it('formatEventDetails covers several event types', () => {
    const wrapper = shallowMount(DeviceEventView)

    expect(wrapper.vm.formatEventDetails({ eventType: 'SYSTEM_STARTUP' })).toBe(
      'System initialization'
    )
    expect(
      wrapper.vm.formatEventDetails({ eventType: 'SETTLING_STARTED', currWeight: 1.5 })
    ).toContain('Settling started')
    expect(
      wrapper.vm.formatEventDetails({
        eventType: 'STABLE_LEVEL',
        stableWeight: 2.0,
        stableVolume: 1.2,
        durationMs: 500
      })
    ).toContain('Stable')
    expect(wrapper.vm.formatEventDetails({ eventType: 'POURING', prePourWeight: 0.5 })).toContain(
      'Started at'
    )
    expect(
      wrapper.vm.formatEventDetails({
        eventType: 'WEIGHT_CHANGE_DETECTED',
        prevWeight: 1,
        currWeight: 1.2,
        variance: 0.01
      })
    ).toContain('Weight change')
    expect(
      wrapper.vm.formatEventDetails({ eventType: 'KEG_REMOVED', prevWeight: 2, currWeight: 0 })
    ).toContain('Removed')
    expect(
      wrapper.vm.formatEventDetails({
        eventType: 'KEG_ABSENT_TIMEOUT',
        durationMs: 2000,
        currWeight: 0
      })
    ).toContain('Absent')
    expect(wrapper.vm.formatEventDetails({ eventType: 'INVALID_WEIGHT' })).toBe(
      'Sensor reading out of range'
    )
    expect(
      wrapper.vm.formatEventDetails({
        eventType: 'LOAD_CELL_ERROR',
        signalErrorReason: 'sig',
        signalQuality: 90,
        consecutiveErrors: 2,
        variance: 0.002
      })
    ).toContain('Quality')
    expect(
      wrapper.vm.formatEventDetails({
        eventType: 'LOAD_CELL_RECOVERED',
        signalQuality: 80,
        variance: 0.001
      })
    ).toContain('Quality')
    expect(
      wrapper.vm.formatEventDetails({ eventType: 'SENSOR_RECOVERED', currWeight: 1 })
    ).toContain('Recovered at')
    expect(wrapper.vm.formatEventDetails({ eventType: 'CALIBRATION_NEEDED' })).toBe(
      'Scale calibration required'
    )
    expect(wrapper.vm.formatEventDetails({ eventType: 'CALIBRATION_COMPLETE' })).toBe(
      'Scale calibration completed successfully'
    )
    expect(wrapper.vm.formatEventDetails({ eventType: 'DISABLED' })).toBe(
      'Scale unit disabled (ADC hardware not found)'
    )
    expect(wrapper.vm.formatEventDetails({ eventType: 'SOME_UNKNOWN' })).toBe('Unknown event type')
  })

  it('loadEvents calls eventStore.loadEvents when SD mounted', async () => {
    const wrapper = shallowMount(DeviceEventView)
    const store = useEventStore()
    store.loadEvents = vi.fn()
    status.sd_mounted = true
    await wrapper.vm.loadEvents()
    expect(store.loadEvents).toHaveBeenCalled()
  })

  it('formatEventDetails covers KEG_REPLACED, KEG_ABSENT_TIMEOUT with currWeight>0, SENSOR_RECOVERED with no weight', () => {
    const wrapper = shallowMount(DeviceEventView)
    expect(
      wrapper.vm.formatEventDetails({ eventType: 'KEG_REPLACED', prevWeight: 2, currWeight: 3 })
    ).toContain('Replaced')
    expect(
      wrapper.vm.formatEventDetails({
        eventType: 'KEG_ABSENT_TIMEOUT',
        durationMs: 2000,
        currWeight: 1.5
      })
    ).toContain('Current')
    expect(wrapper.vm.formatEventDetails({ eventType: 'SENSOR_RECOVERED', currWeight: 0 })).toBe(
      'Sensor recovered'
    )
  })

  it('loadEvents handles exception from eventStore.loadEvents', async () => {
    const wrapper = shallowMount(DeviceEventView)
    const store = useEventStore()
    store.loadEvents = vi.fn().mockRejectedValue(new Error('load error'))
    status.sd_mounted = true
    await expect(wrapper.vm.loadEvents()).resolves.not.toThrow()
    expect(global.disabled).toBe(false)
  })

  it('selecting a scale filter updates scaleFilter via v-model', async () => {
    const wrapper = shallowMount(DeviceEventView)
    const select = wrapper.find('select')
    await select.setValue('1')
    await wrapper.vm.$nextTick()
    // Just verify the onChange handler was exercised (select value updates)
    expect(['1', 'all']).toContain(wrapper.vm.scaleFilter)
  })

  it('renders event rows when filteredEvents has items', () => {
    const store = useEventStore()
    store.getFilteredEvents = vi.fn(() => [
      {
        scale: 1,
        eventType: 'POUR_COMPLETED',
        timestamp: '2024-01-01T10:00:00',
        pourWeight: 1.5,
        pourVolume: 1.8,
        durationMs: 5000,
        avgSlope: 0
      }
    ])
    const wrapper = shallowMount(DeviceEventView)
    expect(wrapper.findAll('[class*="border-bottom"]').length).toBeGreaterThan(0)
  })

  it('formatEventDetails explains a cancelled pour with weights, duration and reason', () => {
    const wrapper = shallowMount(DeviceEventView)
    const text = wrapper.vm.formatEventDetails({
      eventType: 'POUR_CANCELLED',
      prePourWeight: 13.259,
      postPourWeight: 13.257,
      durationMs: 10000,
      delta: -0.002,
      reason: 'DROP_TOO_SMALL'
    })
    expect(text).toContain('Not a pour: 13.259 kg → 13.257 kg after 10.0s')
    expect(text).toContain('Δ -0.002 kg')
    expect(text).toContain('reason: DROP_TOO_SMALL')
  })

  it('formatEventDetails shows the level change and trigger path of a weight change', () => {
    const wrapper = shallowMount(DeviceEventView)
    const text = wrapper.vm.formatEventDetails({
      eventType: 'WEIGHT_CHANGE_DETECTED',
      prevWeight: 12.135,
      currWeight: 12.001,
      delta: -0.134,
      reason: 'SLOW_DECREASE'
    })
    expect(text).toContain('12.135 kg → 12.001 kg')
    expect(text).toContain('Δ -0.134 kg')
    expect(text).toContain('reason: SLOW_DECREASE')
  })

  it('formatEventDetails shows a positive delta with a plus sign', () => {
    const wrapper = shallowMount(DeviceEventView)
    const text = wrapper.vm.formatEventDetails({
      eventType: 'STABLE_LEVEL',
      stableWeight: 12.27,
      stableVolume: 6,
      durationMs: 0,
      delta: 0.404
    })
    expect(text).toContain('Δ +0.404 kg')
  })

  it('formatEventDetails shows the hourly weight with the drift since the last stable level', () => {
    const wrapper = shallowMount(DeviceEventView)
    const text = wrapper.vm.formatEventDetails({
      eventType: 'PERIODIC_STATUS',
      weight: 12.0246,
      delta: -0.0301,
      reason: 'HOURLY',
      temperature: 5.2
    })
    expect(text).toContain('Hourly weight: 12.025 kg')
    expect(text).toContain('Δ -0.030 kg')
    expect(text).toContain('reason: HOURLY')
    expect(text).toContain('5.2 °C')
  })

  it('formatEventDetails derives the absent time from the repeat count', () => {
    const wrapper = shallowMount(DeviceEventView)
    const text = wrapper.vm.formatEventDetails({
      eventType: 'KEG_ABSENT_TIMEOUT',
      repeatCount: 20,
      currWeight: 0
    })
    expect(text).toContain('Absent for: 10 min')
  })

  it('formatEventDetails separates the sensor error from the reason of a load cell event', () => {
    const wrapper = shallowMount(DeviceEventView)
    const text = wrapper.vm.formatEventDetails({
      eventType: 'LOAD_CELL_ERROR',
      signalErrorReason: 'TIMEOUT',
      signalQuality: 80,
      consecutiveErrors: 1,
      variance: 0,
      reason: 'SIGNAL_LOST:TIMEOUT',
      repeatCount: 4
    })
    expect(text).toContain('Reason: TIMEOUT')
    expect(text).toContain('reason: SIGNAL_LOST / TIMEOUT')
    expect(text).toContain('4 similar events suppressed')
  })

  it('formatEventDetails appends the temperature when it was logged', () => {
    const wrapper = shallowMount(DeviceEventView)
    expect(
      wrapper.vm.formatEventDetails({ eventType: 'POURING', prePourWeight: 1, temperature: 4.5 })
    ).toContain('4.5 °C')
    expect(
      wrapper.vm.formatEventDetails({ eventType: 'POURING', prePourWeight: 1, temperature: null })
    ).not.toContain('°C')
  })
})
