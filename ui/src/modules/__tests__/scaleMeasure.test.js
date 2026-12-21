import { readSettledWeight } from '../scaleMeasure'
import { sharedHttpClient as http } from '@mp-se/espframework-ui-components'

const reply = (w) => ({ scale_busy: false, scales: [{ index: 0, weight: w }] })

describe('readSettledWeight', () => {
  afterEach(() => {
    vi.useRealTimers()
    vi.restoreAllMocks()
  })

  it('returns the mean of eight new, steady readings', async () => {
    vi.useFakeTimers()
    let n = 0
    vi.spyOn(http, 'getJson').mockImplementation(async () => reply(1 + (n++ % 2) * 0.001))

    const p = readSettledWeight(0)
    await vi.advanceTimersByTimeAsync(20000)

    expect(await p).toBeCloseTo(1.0005, 4)
  })

  it('does not count the same reading twice (the scale updates slower than we poll)', async () => {
    vi.useFakeTimers()
    // each reading is seen three times before the next one arrives, and the
    // weight is still climbing, so it must not be taken for settled
    let calls = 0
    const spy = vi.spyOn(http, 'getJson').mockImplementation(async () => {
      const step = Math.floor(calls++ / 3)
      return reply(step < 8 ? step * 0.2 : 1.6)
    })

    let result = null
    const p = readSettledWeight(0).then((v) => (result = v))

    // 8 polls would have been enough if repeats were counted
    await vi.advanceTimersByTimeAsync(8000)
    expect(result).toBeNull()

    // once eight new readings at the final level have arrived it settles
    let n = 0
    spy.mockImplementation(async () => reply(1.6 + (n++ % 2) * 0.001))
    await vi.advanceTimersByTimeAsync(30000)
    await p
    expect(result).toBeCloseTo(1.6005, 3)
  })

  it('gives up when the weight keeps moving', async () => {
    vi.useFakeTimers()
    let n = 0
    vi.spyOn(http, 'getJson').mockImplementation(async () => reply(n++ * 0.1))

    const p = readSettledWeight(0).catch((e) => e)
    await vi.advanceTimersByTimeAsync(130000)

    expect((await p).message).toMatch(/did not settle/)
  })

  it('gives up when the device keeps returning one value', async () => {
    vi.useFakeTimers()
    vi.spyOn(http, 'getJson').mockResolvedValue(reply(1))

    const p = readSettledWeight(0).catch((e) => e)
    await vi.advanceTimersByTimeAsync(130000)

    expect((await p).message).toMatch(/did not settle/)
  })

  it('reports a device without live weight', async () => {
    vi.spyOn(http, 'getJson').mockResolvedValue({ scale_busy: false, scales: [{}] })
    await expect(readSettledWeight(0)).rejects.toThrow(/live weight/)
  })
})
