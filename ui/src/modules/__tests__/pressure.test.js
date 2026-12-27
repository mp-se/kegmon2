import { formatPressure } from '../pressure'

describe('formatPressure', () => {
  it('formats kPa with one decimal and the proper label', () => {
    expect(formatPressure(82, 'kpa')).toBe('82.0 kPa')
  })

  it('formats bar with two decimals', () => {
    expect(formatPressure(0.82, 'bar')).toBe('0.82 bar')
  })

  it('formats psi in upper case', () => {
    expect(formatPressure(11.9, 'psi')).toBe('11.9 PSI')
  })

  it('reports a missing reading', () => {
    expect(formatPressure(null, 'kpa')).toBe('No reading')
    expect(formatPressure(undefined, 'kpa')).toBe('No reading')
  })

  it('keeps an unknown unit as it is', () => {
    expect(formatPressure(1, 'atm')).toBe('1.0 atm')
  })
})
