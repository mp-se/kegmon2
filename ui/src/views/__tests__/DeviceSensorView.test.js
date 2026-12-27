import { shallowMount } from '@vue/test-utils'
import DeviceSensorView from '@/views/DeviceSensorView.vue'
import { validateCurrentForm } from '@mp-se/espframework-ui-components'
import { sharedHttpClient as http } from '@mp-se/espframework-ui-components'
import { config, global, status } from '@/modules/pinia'

describe('DeviceSensorView', () => {
  it('mounts', () => {
    const wrapper = shallowMount(DeviceSensorView)
    expect(wrapper.exists()).toBe(true)
  })

  it('save does not call saveAll when the form is invalid', () => {
    config.saveAll = vi.fn()
    vi.mocked(validateCurrentForm).mockReturnValueOnce(false)
    const wrapper = shallowMount(DeviceSensorView)
    wrapper.vm.save()
    expect(config.saveAll).not.toHaveBeenCalled()
  })

  it('save calls saveAll when the form is valid', () => {
    config.saveAll = vi.fn()
    vi.mocked(validateCurrentForm).mockReturnValueOnce(true)
    const wrapper = shallowMount(DeviceSensorView)
    wrapper.vm.save()
    expect(config.saveAll).toHaveBeenCalled()
  })

  it('calibrate asks the device, then reloads the config', async () => {
    vi.useFakeTimers()
    global.clearMessages = vi.fn()
    config.load = vi.fn(async () => true)
    status.load = vi.fn(async () => true)
    http.getJson.mockResolvedValueOnce({ success: true, message: 'ok' })
    const wrapper = shallowMount(DeviceSensorView)
    const done = wrapper.vm.calibrate()
    await vi.advanceTimersByTimeAsync(3000)
    await done
    vi.useRealTimers()
    expect(http.getJson).toHaveBeenCalledWith('api/pressure/calibrate')
    expect(config.load).toHaveBeenCalled()
    expect(global.messageSuccess).toBe('Pressure sensor calibrated')
    expect(global.disabled).toBe(false)
  })

  it('calibrate reports the device message when it is refused', async () => {
    global.clearMessages = vi.fn()
    http.getJson.mockResolvedValueOnce({ success: false, message: 'No pressure sensor found' })
    const wrapper = shallowMount(DeviceSensorView)
    await wrapper.vm.calibrate()
    expect(global.messageError).toBe('No pressure sensor found')
    expect(global.disabled).toBe(false)
  })

  it('calibrate reports a network failure', async () => {
    global.clearMessages = vi.fn()
    http.getJson.mockRejectedValueOnce(new Error('offline'))
    const wrapper = shallowMount(DeviceSensorView)
    await wrapper.vm.calibrate()
    expect(global.messageError).toBe('Failed to calibrate the pressure sensor')
    expect(global.disabled).toBe(false)
  })

  it('restart calls config.restart', async () => {
    config.restart = vi.fn(async () => {})
    const wrapper = shallowMount(DeviceSensorView)
    await wrapper.vm.restart()
    expect(config.restart).toHaveBeenCalled()
  })
})
