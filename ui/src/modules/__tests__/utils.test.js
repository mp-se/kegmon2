import { describe, it, expect } from 'vitest'
import {
  weightKgToLbs,
  weightLbsToKg,
  volumeCLtoUSOZ,
  volumeCLtoUKOZ,
  settledMean,
  evaluateCheck,
  canZero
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
})
