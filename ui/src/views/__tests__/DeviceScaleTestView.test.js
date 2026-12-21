import { shallowMount, flushPromises } from '@vue/test-utils'
import DeviceScaleTestView from '@/views/DeviceScaleTestView.vue'
import { global, config } from '@/modules/pinia'
import { sharedHttpClient as http } from '@mp-se/espframework-ui-components'

const scalesJson = (w0, w1) => ({
  scale_busy: false,
  scales: [
    { index: 0, connected: true, state: 'Stable', weight: w0, signal_quality: 100 },
    { index: 1, connected: true, state: 'InvalidWeight', weight: w1 },
    { index: 2, connected: false }
  ]
})

describe('DeviceScaleTestView', () => {
  beforeEach(() => {
    global.clearMessages = vi.fn()
    global.messageError = ''
    global.messageSuccess = ''
    config.dark_mode = false
    config.isWeightKg = true
    config.isWeightLbs = false
    config.weight_unit = 'kg'
  })

  afterEach(() => {
    vi.useRealTimers()
    vi.restoreAllMocks()
  })

  it('lists the connected scales and picks the first one for the test', async () => {
    vi.spyOn(http, 'getJson').mockResolvedValue(scalesJson(9.17, -0.4))
    const wrapper = shallowMount(DeviceScaleTestView)
    await flushPromises()

    expect(wrapper.vm.connectedScales.map((s) => s.index)).toEqual([0, 1])
    expect(wrapper.vm.scaleOptions).toEqual([
      { label: 'Scale 1', value: 0 },
      { label: 'Scale 2', value: 1 }
    ])
    expect(wrapper.vm.testScale).toBe(0)
    wrapper.unmount()
  })

  it('polls while mounted and stops when unmounted', async () => {
    vi.useFakeTimers()
    const spy = vi.spyOn(http, 'getJson').mockResolvedValue(scalesJson(0, 0))
    const wrapper = shallowMount(DeviceScaleTestView)
    await vi.advanceTimersByTimeAsync(0)
    const first = spy.mock.calls.length

    await vi.advanceTimersByTimeAsync(4100)
    expect(spy.mock.calls.length).toBeGreaterThan(first)

    wrapper.unmount()
    const after = spy.mock.calls.length
    await vi.advanceTimersByTimeAsync(10000)
    expect(spy.mock.calls.length).toBe(after)
  })

  it('zero posts to the zero endpoint and waits until the device is idle', async () => {
    vi.spyOn(http, 'getJson').mockResolvedValue(scalesJson(-0.4, 0))
    const post = vi.spyOn(http, 'postJson').mockResolvedValue({})
    const wrapper = shallowMount(DeviceScaleTestView)
    await flushPromises()

    await wrapper.vm.zero(0)

    expect(post).toHaveBeenCalledWith('api/scale/zero', { scale_index: 0 })
    expect(global.messageSuccess).toMatch(/Scale 1 zeroed/)
    expect(wrapper.vm.busy).toBe(false)
    wrapper.unmount()
  })

  it('zero reports an error and frees the page', async () => {
    vi.spyOn(http, 'getJson').mockResolvedValue(scalesJson(0, 0))
    vi.spyOn(http, 'postJson').mockRejectedValue(new Error('network'))
    const wrapper = shallowMount(DeviceScaleTestView)
    await flushPromises()

    await wrapper.vm.zero(1)

    expect(global.messageError).toMatch(/network/)
    expect(wrapper.vm.busy).toBe(false)
    wrapper.unmount()
  })

  it('measure adds a result per measurement', async () => {
    vi.useFakeTimers()
    // every reading differs a little, as a new reading from the device does
    let reading = 1.004
    let n = 0
    vi.spyOn(http, 'getJson').mockImplementation(async () =>
      scalesJson(reading + (n++ % 7) * 1e-5, 0)
    )
    const wrapper = shallowMount(DeviceScaleTestView)
    await vi.advanceTimersByTimeAsync(0)
    wrapper.vm.testScale = 0
    wrapper.vm.testWeight = 1

    let p = wrapper.vm.measure()
    await vi.advanceTimersByTimeAsync(10000)
    await p
    expect(wrapper.vm.results).toHaveLength(1)
    expect(wrapper.vm.results[0].status).toBe('ok')
    expect(wrapper.vm.results[0].scale).toBe(0)

    reading = 0.63
    p = wrapper.vm.measure()
    await vi.advanceTimersByTimeAsync(10000)
    await p
    expect(wrapper.vm.results).toHaveLength(2)
    expect(wrapper.vm.results[1].status).toBe('fail')
    expect(wrapper.vm.busy).toBe(false)
    wrapper.unmount()
  })

  it('measure converts pounds and rejects a negative weight', async () => {
    vi.spyOn(http, 'getJson').mockResolvedValue(scalesJson(0, 0))
    const wrapper = shallowMount(DeviceScaleTestView)
    await flushPromises()

    wrapper.vm.testWeight = -1
    await wrapper.vm.measure()
    expect(global.messageError).toMatch(/0 \(empty scale\)/)
    expect(wrapper.vm.results).toHaveLength(0)

    config.isWeightKg = false
    config.isWeightLbs = true
    expect(wrapper.vm.toDisplay(1)).toBeCloseTo(2.2046, 3)
    wrapper.unmount()
  })

  it('measure reports a scale that does not settle', async () => {
    vi.useFakeTimers()
    let n = 0
    vi.spyOn(http, 'getJson').mockImplementation(async () => scalesJson(n++ * 0.1, 0))
    const wrapper = shallowMount(DeviceScaleTestView)
    await vi.advanceTimersByTimeAsync(0)

    const p = wrapper.vm.measure()
    await vi.advanceTimersByTimeAsync(130000)
    await p

    expect(global.messageError).toMatch(/did not settle/)
    expect(wrapper.vm.results).toHaveLength(0)
    wrapper.unmount()
  })
})
