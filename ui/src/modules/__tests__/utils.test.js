import { describe, it, expect } from 'vitest'
import {
  weightKgToLbs,
  weightLbsToKg,
  volumeCLtoUSOZ,
  volumeCLtoUKOZ,
  settledMean,
  evaluateCheck,
  canZero,
  weightCombinations,
  linearFit,
  evaluateLinearity,
  deviationSeries,
  sweepReport
} from '../utils'

describe('utils', () => {
  // --- weightKgToLbs ---
  it('weightKgToLbs converts 1 kg to ~2.2046 lbs', () => {
    expect(weightKgToLbs(1)).toBeCloseTo(2.2046, 3)
  })

  it('weightKgToLbs converts 0 kg to 0 lbs', () => {
    expect(weightKgToLbs(0)).toBe(0)
  })

  it('weightKgToLbs converts 10 kg correctly', () => {
    expect(weightKgToLbs(10)).toBeCloseTo(22.046, 2)
  })

  it('weightKgToLbs handles negative values', () => {
    expect(weightKgToLbs(-1)).toBeCloseTo(-2.2046, 3)
  })

  // --- weightLbsToKg ---
  it('weightLbsToKg converts 1 lbs to ~0.4536 kg', () => {
    expect(weightLbsToKg(1)).toBeCloseTo(0.4536, 3)
  })

  it('weightLbsToKg converts 0 lbs to 0 kg', () => {
    expect(weightLbsToKg(0)).toBe(0)
  })

  it('weightLbsToKg is inverse of weightKgToLbs', () => {
    expect(weightLbsToKg(weightKgToLbs(5))).toBeCloseTo(5, 5)
  })

  // --- volumeCLtoUSOZ ---
  it('volumeCLtoUSOZ converts 100 cl to ~33.8 US fl oz', () => {
    expect(volumeCLtoUSOZ(100)).toBeCloseTo(33.814, 2)
  })

  it('volumeCLtoUSOZ converts 0 cl to 0', () => {
    expect(volumeCLtoUSOZ(0)).toBe(0)
  })

  it('volumeCLtoUSOZ converts 33 cl (a standard can) to ~11.16 oz', () => {
    expect(volumeCLtoUSOZ(33)).toBeCloseTo(11.16, 1)
  })

  // --- volumeCLtoUKOZ ---
  it('volumeCLtoUKOZ converts 100 cl to ~35.12 UK fl oz', () => {
    expect(volumeCLtoUKOZ(100)).toBeCloseTo(35.12, 1)
  })

  it('volumeCLtoUKOZ converts 0 cl to 0', () => {
    expect(volumeCLtoUKOZ(0)).toBe(0)
  })

  it('volumeCLtoUKOZ result is larger than US oz for same volume', () => {
    expect(volumeCLtoUKOZ(100)).toBeGreaterThan(volumeCLtoUSOZ(100))
  })

  // --- settledMean ---
  it('settledMean needs enough samples', () => {
    expect(settledMean([1, 1, 1])).toBeNull()
  })

  it('settledMean returns the mean of a flat window', () => {
    expect(settledMean([1, 1, 1, 1, 1, 1, 1, 1.005])).toBeCloseTo(1.000625, 5)
  })

  it('settledMean rejects a moving window and only looks at the latest samples', () => {
    expect(settledMean([0, 0.2, 0.5, 0.8, 1, 1, 1, 1])).toBeNull()
    expect(settledMean([0, 0, 1, 1, 1, 1, 1, 1, 1, 1])).toBeCloseTo(1, 5)
  })

  // --- evaluateCheck ---
  it('evaluateCheck judges a known weight in percent', () => {
    expect(evaluateCheck(1, 1.005).status).toBe('ok')
    expect(evaluateCheck(6.1, 6.1 * 1.02).status).toBe('warn')
    const bad = evaluateCheck(1, 0.63)
    expect(bad.status).toBe('fail')
    expect(bad.deviationPct).toBeCloseTo(-37, 5)
    expect(bad.deviationKg).toBeCloseTo(-0.37, 5)
  })

  it('evaluateCheck uses a floor for small weights', () => {
    expect(evaluateCheck(0.5, 0.509).status).toBe('ok')
    expect(evaluateCheck(0.5, 0.52).status).toBe('warn')
    expect(evaluateCheck(0.5, 0.55).status).toBe('fail')
  })

  it('evaluateCheck judges an empty scale in kg', () => {
    expect(evaluateCheck(0, 0.01).status).toBe('ok')
    expect(evaluateCheck(0, -0.04).status).toBe('warn')
    const bad = evaluateCheck(0, -0.4)
    expect(bad.status).toBe('fail')
    expect(bad.deviationPct).toBeNull()
  })

  // --- canZero ---
  it('canZero only allows a scale close to empty', () => {
    expect(canZero(-0.4)).toBe(true)
    expect(canZero(0.9)).toBe(true)
    expect(canZero(6.1)).toBe(false)
    expect(canZero(undefined)).toBe(false)
  })

  // --- weightCombinations ---
  it('weightCombinations gives all distinct sums lightest first', () => {
    const c = weightCombinations([6.13, 3.86, 0.89])
    expect(c.map((x) => Number(x.kg.toFixed(2)))).toEqual([
      0.89, 3.86, 4.75, 6.13, 7.02, 9.99, 10.88
    ])
    expect(c[2].parts.slice().sort((a, b) => a - b)).toEqual([0.89, 3.86])
  })

  it('weightCombinations drops equal sums', () => {
    expect(weightCombinations([1, 1])).toHaveLength(2)
  })

  // --- linearFit ---
  it('linearFit needs three different weights', () => {
    expect(
      linearFit([
        { x: 0, y: 0 },
        { x: 1, y: 1 },
        { x: 1, y: 1.01 }
      ])
    ).toBeNull()
  })

  it('linearFit finds gain, zero offset and a bent point', () => {
    const pts = [0, 1, 2, 4, 8].map((x) => ({ x, y: -0.025 + 0.99 * x }))
    const f = linearFit(pts)
    expect(f.slope).toBeCloseTo(0.99, 6)
    expect(f.intercept).toBeCloseTo(-0.025, 6)
    expect(f.maxResidual).toBeLessThan(1e-9)
    expect(evaluateLinearity(f)).toBe('ok')

    pts[3].y += 0.08
    const bent = linearFit(pts)
    expect(bent.maxResidual).toBeGreaterThan(0.05)
    expect(evaluateLinearity(bent)).toBe('fail')
  })

  it('evaluateLinearity uses 0.1 % / 0.3 % of the heaviest weight', () => {
    expect(evaluateLinearity({ maxResidual: 0.01, maxX: 10 })).toBe('ok')
    expect(evaluateLinearity({ maxResidual: 0.02, maxX: 10 })).toBe('warn')
    expect(evaluateLinearity({ maxResidual: 0.05, maxX: 10 })).toBe('fail')
    expect(evaluateLinearity({ maxResidual: 0.04, maxX: 20 })).toBe('warn')
  })

  // --- deviationSeries ---
  it('deviationSeries splits up and down and gives the line as deviation', () => {
    const pts = [0, 1, 2, 4, 2, 1, 0].map((x) => ({ x, y: -0.02 + 0.99 * x }))
    const fit = linearFit(pts)
    const s = deviationSeries(pts, fit)

    expect(s.up.map((p) => p.x)).toEqual([0, 1, 2, 4])
    expect(s.down.map((p) => p.x)).toEqual([2, 1, 0])
    expect(s.up[0].y).toBeCloseTo(-0.02, 6)
    expect(s.up[3].y).toBeCloseTo(-0.02 - 0.01 * 4, 6)
    expect(s.line[0]).toEqual({ x: 0, y: expect.closeTo(-0.02, 6) })
    expect(s.line[1].x).toBe(4)
    expect(s.line[1].y).toBeCloseTo(-0.06, 6)
  })

  it('deviationSeries keeps the direction for a repeated weight', () => {
    const pts = [0, 1, 1, 2].map((x) => ({ x, y: x }))
    const s = deviationSeries(pts, { intercept: 0, slope: 1, maxX: 2 })
    expect(s.up).toHaveLength(4)
    expect(s.down).toHaveLength(0)
  })

  // --- sweepReport ---
  it('sweepReport writes the table in the layout of the results file', () => {
    const rows = [
      {
        label: 'Empty',
        expectedKg: 0,
        measuredKg: 0.005,
        deviationKg: 0.005,
        residualKg: 0.038,
        status: 'ok'
      },
      {
        label: '3.86 + 0.89',
        expectedKg: 4.75,
        measuredKg: 4.667,
        deviationKg: -0.083,
        residualKg: -0.021,
        status: 'warn'
      },
      {
        label: '0.89',
        expectedKg: 0.89,
        measuredKg: 0.83,
        deviationKg: -0.06,
        residualKg: null,
        status: 'fail'
      }
    ]
    const fit = { slope: 0.994, intercept: -0.0329, maxResidual: 0.0379, maxX: 10.88 }
    const text = sweepReport({
      scale: 0,
      when: new Date(2026, 11, 21, 15, 4),
      info: { sampling_rate: 10, scale_factor: -21601.91, scale_offset: 56181 },
      rows,
      fit,
      linearity: 'fail'
    })
    const lines = text.split('\n')

    expect(lines[0]).toBe('Scale test, scale 1, 2026-12-21 15:04')
    expect(lines[1]).toBe('Sample rate and calibration: 10 SPS, factor -21601.91, offset 56181')
    expect(lines[2]).toBe(
      'Gain error -0.60 %, zero offset -33 g, largest distance from line 38 g (0.35 % of 10.88 kg), linearity Fail'
    )
    expect(lines[4]).toBe(
      '| # | Load | Expected kg | Measured kg | Deviation g | From line g | Result |'
    )
    expect(lines[6]).toBe('| 1 | Empty | 0.000 | 0.005 | +5 | +38 | OK |')
    expect(lines[7]).toBe('| 2 | 3.86 + 0.89 | 4.750 | 4.667 | -83 | -21 | Check |')
    expect(lines[8]).toBe('| 3 | 0.89 | 0.890 | 0.830 | -60 | - | Fail |')
    expect(text.endsWith('\n')).toBe(true)
  })

  it('sweepReport leaves out what it does not know', () => {
    const text = sweepReport({
      scale: 2,
      when: new Date(2026, 0, 5, 9, 7),
      info: null,
      rows: [],
      fit: null,
      linearity: null
    })
    expect(text).toMatch(/^Scale test, scale 3, 2026-01-05 09:07\n\n\| # \|/)
    expect(text).not.toMatch(/Sample rate/)
    expect(text).not.toMatch(/Gain error/)
  })
})
