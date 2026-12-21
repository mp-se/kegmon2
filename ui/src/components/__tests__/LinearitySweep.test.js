import { shallowMount, flushPromises } from '@vue/test-utils'
import LinearitySweep from '@/components/LinearitySweep.vue'
import { global, config } from '@/modules/pinia'
import { sharedHttpClient as http } from '@mp-se/espframework-ui-components'

// A scale that reads 0.5 % low with a zero of -0.02 kg, the load is set by `load`
let load = 0
let n = 0
// every reading differs a little, as a new reading from the device does
const mockLoad = () =>
  vi.spyOn(http, 'getJson').mockImplementation(async () => ({
    scale_busy: false,
    scales: [
      {
        index: 0,
        connected: true,
        state: 'Stable',
        weight: -0.02 + 0.995 * load + (n++ % 7) * 1e-5
      }
    ]
  }))

const mountSweep = (props = {}) => shallowMount(LinearitySweep, { props: { scale: 0, ...props } })

// Runs the whole plan; `tweak` may change the load that is put on the scale
async function runSweep(wrapper, tweak = (kg) => kg) {
  const total = wrapper.vm.sweep.plan.length
  for (let i = 0; i < total; i++) {
    load = tweak(wrapper.vm.sweepStep.kg)
    const p = wrapper.vm.measure()
    await vi.advanceTimersByTimeAsync(10000)
    await p
  }
}

describe('LinearitySweep', () => {
  beforeEach(() => {
    load = 0
    n = 0
    global.clearMessages = vi.fn()
    global.messageError = ''
    global.messageSuccess = ''
    config.dark_mode = false
    config.isWeightKg = true
    config.isWeightLbs = false
    config.weight_unit = 'kg'
    // jsdom has no canvas; the graph has its own test below
    vi.spyOn(HTMLCanvasElement.prototype, 'getContext').mockReturnValue(null)
  })

  afterEach(() => {
    vi.useRealTimers()
    vi.restoreAllMocks()
  })

  it('starts from the weights it is given', () => {
    expect(mountSweep({ initialWeights: [6.13] }).vm.refWeights).toEqual([6.13, 0, 0])
    expect(mountSweep().vm.refWeights).toEqual([0, 0, 0])
  })

  it('needs two reference weights', () => {
    const wrapper = mountSweep({ initialWeights: [1] })
    wrapper.vm.startSweep()
    expect(global.messageError).toMatch(/at least two/)
    expect(wrapper.vm.sweep).toBeNull()
  })

  it('plans empty, up, down, empty with the heaviest part first in the label', () => {
    const wrapper = mountSweep({ initialWeights: [6.13, 3.86, 0.89] })
    wrapper.vm.startSweep()

    const plan = wrapper.vm.sweep.plan.map((p) => Number(p.kg.toFixed(2)))
    expect(plan).toEqual([
      0, 0.89, 3.86, 4.75, 6.13, 7.02, 9.99, 10.88, 9.99, 7.02, 6.13, 4.75, 3.86, 0.89, 0
    ])
    expect(wrapper.vm.sweep.plan[3].label).toBe('3.86 + 0.89')
    expect(wrapper.vm.sweep.plan[7].label).toBe('6.13 + 3.86 + 0.89')

    wrapper.vm.stopSweep()
    expect(wrapper.vm.sweep).toBeNull()
    wrapper.vm.includeDescending = false
    wrapper.vm.startSweep()
    expect(wrapper.vm.sweep.plan).toHaveLength(9)
  })

  it('measures every step, ends itself and fits a line', async () => {
    vi.useFakeTimers()
    mockLoad()
    const wrapper = mountSweep({ initialWeights: [6.13, 3.86, 0.89] })
    wrapper.vm.includeDescending = false
    wrapper.vm.startSweep()
    const total = wrapper.vm.sweep.plan.length

    await runSweep(wrapper)

    expect(wrapper.vm.sweep).toBeNull()
    expect(global.messageSuccess).toMatch(/sweep is finished/)
    expect(wrapper.vm.results).toHaveLength(total)
    expect(wrapper.vm.results[1].label).toBe('0.89')
    expect(wrapper.vm.busy).toBe(false)

    const fit = wrapper.vm.fit
    expect(fit.slope).toBeCloseTo(0.995, 4)
    expect(fit.intercept).toBeCloseTo(-0.02, 4)
    expect(wrapper.vm.linearity).toBe('ok')
    expect(wrapper.vm.rows[3].residualKg).toBeCloseTo(0, 4)
    expect(wrapper.vm.summary).toMatch(/straight line/)
  })

  it('reports busy while it measures', async () => {
    vi.useFakeTimers()
    mockLoad()
    const wrapper = mountSweep({ initialWeights: [1, 2, 0] })
    wrapper.vm.startSweep()

    const p = wrapper.vm.measure()
    await vi.advanceTimersByTimeAsync(10000)
    await p

    expect(wrapper.emitted('update:busy').map((e) => e[0])).toEqual([true, false])
  })

  it('flags a load that bends away from the line', async () => {
    vi.useFakeTimers()
    mockLoad()
    const wrapper = mountSweep({ initialWeights: [6.13, 3.86, 0.89] })
    wrapper.vm.includeDescending = false
    wrapper.vm.startSweep()

    // the heavy end reads low
    await runSweep(wrapper, (kg) => (kg > 9 ? kg - 0.15 : kg))

    expect(wrapper.vm.linearity).not.toBe('ok')
    expect(wrapper.vm.summary).toMatch(/not follow a straight line/)
  })

  it('a measurement error keeps the step so it can be repeated', async () => {
    vi.spyOn(http, 'getJson').mockResolvedValue({
      scale_busy: false,
      scales: [{ index: 0, connected: true }]
    })
    const wrapper = mountSweep({ initialWeights: [1, 2, 0] })
    wrapper.vm.startSweep()

    await wrapper.vm.measure()

    expect(wrapper.vm.sweep.pos).toBe(0)
    expect(wrapper.vm.results).toHaveLength(0)
    expect(global.messageError).toMatch(/live weight/)
    expect(wrapper.vm.busy).toBe(false)
  })

  it('a new sweep starts with an empty result', async () => {
    vi.useFakeTimers()
    mockLoad()
    const wrapper = mountSweep({ initialWeights: [1, 2, 0] })
    wrapper.vm.startSweep()
    const p = wrapper.vm.measure()
    await vi.advanceTimersByTimeAsync(10000)
    await p
    expect(wrapper.vm.results).toHaveLength(1)

    wrapper.vm.startSweep()
    expect(wrapper.vm.results).toHaveLength(0)
  })

  describe('graph', () => {
    const fill = (wrapper, xs) => {
      wrapper.vm.results = xs.map((x) => ({
        label: '',
        expectedKg: x,
        measuredKg: -0.02 + 0.99 * x,
        deviationKg: 0,
        deviationPct: null,
        status: 'ok'
      }))
    }

    it('has no graph data before there are three different weights', () => {
      const wrapper = mountSweep()
      fill(wrapper, [0, 1])
      expect(wrapper.vm.chartData).toBeNull()
    })

    it('splits the points into going up, going down and the fitted line in grams', () => {
      const wrapper = mountSweep()
      fill(wrapper, [0, 1, 4, 1, 0])

      const sets = wrapper.vm.chartData.datasets
      expect(sets.map((d) => d.label)).toEqual(['Going up', 'Going down', 'Fitted line'])
      expect(sets[0].data.map((p) => p.x)).toEqual([0, 1, 4])
      expect(sets[0].data[2].y).toBeCloseTo(-0.02 * 1000 - 0.01 * 4 * 1000, 3)
      expect(sets[2].data).toHaveLength(2)
    })

    it('leaves out the going-down series when only going up', () => {
      const wrapper = mountSweep()
      fill(wrapper, [0, 1, 4])
      expect(wrapper.vm.chartData.datasets.map((d) => d.label)).toEqual(['Going up', 'Fitted line'])
    })

    it('draws on a canvas and cleans up', async () => {
      const getContext = vi.spyOn(HTMLCanvasElement.prototype, 'getContext').mockReturnValue({})
      const wrapper = shallowMount(LinearitySweep, {
        props: { scale: 0 },
        attachTo: document.body
      })

      fill(wrapper, [0, 1, 4])
      await flushPromises()
      expect(getContext).toHaveBeenCalled()
      expect(wrapper.find('canvas').exists()).toBe(true)

      wrapper.vm.results = []
      await flushPromises()
      expect(wrapper.find('canvas').exists()).toBe(false)
      wrapper.unmount()
    })
  })

  describe('copy results', () => {
    const withResults = () => {
      const wrapper = mountSweep()
      wrapper.vm.results = [0, 1, 4].map((x) => ({
        label: x ? String(x) : 'Empty',
        expectedKg: x,
        measuredKg: -0.02 + 0.99 * x,
        deviationKg: -0.02 - 0.01 * x,
        deviationPct: null,
        status: 'ok'
      }))
      return wrapper
    }

    it('copies a report with the sample rate and calibration of the scale', async () => {
      vi.spyOn(http, 'getJson').mockResolvedValue({
        scale_busy: false,
        scales: [{ index: 0, sampling_rate: 10, scale_factor: 123.5, scale_offset: 77 }]
      })
      let copied = ''
      Object.defineProperty(window, 'isSecureContext', { value: true, configurable: true })
      Object.defineProperty(navigator, 'clipboard', {
        value: { writeText: async (t) => (copied = t) },
        configurable: true
      })

      const wrapper = withResults()
      await wrapper.vm.copyResults()

      expect(copied).toMatch(/^Scale test, scale 1, \d{4}-\d\d-\d\d \d\d:\d\d\n/)
      expect(copied).toMatch(/Sample rate and calibration: 10 SPS, factor 123.5, offset 77/)
      expect(copied).toMatch(/\| 3 \| 4 \| 4.000 \| 3.940 \|/)
      expect(global.messageSuccess).toMatch(/copied/)
    })

    it('still copies when the device cannot be reached, and reports a failed copy', async () => {
      vi.spyOn(http, 'getJson').mockRejectedValue(new Error('offline'))
      Object.defineProperty(window, 'isSecureContext', { value: false, configurable: true })
      document.execCommand = vi.fn().mockReturnValue(false)

      const wrapper = withResults()
      await wrapper.vm.copyResults()

      expect(document.execCommand).toHaveBeenCalledWith('copy')
      expect(global.messageError).toMatch(/Could not copy/)
    })
  })
})
