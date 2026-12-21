import { copyText } from '../clipboard'

describe('copyText', () => {
  afterEach(() => {
    vi.restoreAllMocks()
    delete document.execCommand
    Object.defineProperty(window, 'isSecureContext', { value: false, configurable: true })
    Object.defineProperty(navigator, 'clipboard', { value: undefined, configurable: true })
  })

  it('uses the clipboard api when the page is secure', async () => {
    const writeText = vi.fn().mockResolvedValue()
    Object.defineProperty(window, 'isSecureContext', { value: true, configurable: true })
    Object.defineProperty(navigator, 'clipboard', { value: { writeText }, configurable: true })

    expect(await copyText('hello')).toBe(true)
    expect(writeText).toHaveBeenCalledWith('hello')
  })

  it('falls back to a textarea over plain http', async () => {
    let selected = ''
    document.execCommand = vi.fn(() => {
      selected = document.querySelector('textarea').value
      return true
    })

    expect(await copyText('plain http')).toBe(true)
    expect(selected).toBe('plain http')
    expect(document.querySelector('textarea')).toBeNull()
  })

  it('falls back when the clipboard api rejects', async () => {
    Object.defineProperty(window, 'isSecureContext', { value: true, configurable: true })
    Object.defineProperty(navigator, 'clipboard', {
      value: { writeText: vi.fn().mockRejectedValue(new Error('denied')) },
      configurable: true
    })
    document.execCommand = vi.fn().mockReturnValue(true)

    expect(await copyText('x')).toBe(true)
    expect(document.execCommand).toHaveBeenCalledWith('copy')
  })

  it('reports failure and cleans up', async () => {
    document.execCommand = vi.fn(() => {
      throw new Error('not allowed')
    })

    expect(await copyText('x')).toBe(false)
    expect(document.querySelector('textarea')).toBeNull()
  })
})
