// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "cypylor/devices/VirtualDeviceBackend.h"

namespace cypylor {

VirtualDeviceBackend::VirtualDeviceBackend(std::uint32_t queueCapacity, std::uint16_t maxDevices)
    : queue_(queueCapacity == 0 ? 1 : queueCapacity) {
    devices_.reserve(maxDevices == 0 ? 1 : maxDevices);
}

Status VirtualDeviceBackend::initialize(IInputSink& sink, std::uint8_t backendSlot) {
    if (backendSlot == 0) {
        return Status{StatusCode::InvalidArgument, "backend slot 0 is reserved"};
    }
    sink_ = &sink;
    slot_ = backendSlot;
    return Status::ok();
}

void VirtualDeviceBackend::shutdown() noexcept {
    if (sink_) {
        for (auto& device : devices_) {
            if (device.alive) {
                sink_->disconnectDevice(device.info.id);
                device.alive = false;
            }
        }
    }
    head_ = 0;
    count_ = 0;
    sink_ = nullptr;
}

void VirtualDeviceBackend::poll(IInputSink& sink) noexcept {
    while (count_ > 0) {
        const Op& op = queue_[head_];
        switch (op.type) {
        case OpType::Raw:
            sink.pushRaw(op.event);
            break;
        case OpType::Connect:
            sink.connectDevice(devices_[op.deviceIndex].info);
            break;
        case OpType::Disconnect:
            sink.disconnectDevice(devices_[op.deviceIndex].info.id);
            break;
        }
        head_ = (head_ + 1) % queue_.size();
        --count_;
    }
}

void VirtualDeviceBackend::enqueue(const Op& op) noexcept {
    if (count_ == queue_.size()) {
        ++dropped_;
        return;
    }
    queue_[(head_ + count_) % queue_.size()] = op;
    ++count_;
}

DeviceId VirtualDeviceBackend::addDevice(DeviceInfo info) noexcept {
    if (!sink_ || devices_.size() == devices_.capacity()) {
        ++dropped_;
        return kInvalidDevice;
    }
    info.id = makeDeviceId(slot_, nextLocalId_++);
    VirtualDevice device;
    device.info = info;
    device.alive = true;
    devices_.push_back(device);
    Op op;
    op.type = OpType::Connect;
    op.deviceIndex = static_cast<std::uint16_t>(devices_.size() - 1);
    enqueue(op);
    return info.id;
}

DeviceId VirtualDeviceBackend::addKeyboard(std::string_view name) noexcept {
    DeviceInfo info;
    info.kind = DeviceKind::Keyboard;
    info.setName(name);
    return addDevice(info);
}

DeviceId VirtualDeviceBackend::addMouse(std::string_view name) noexcept {
    DeviceInfo info;
    info.kind = DeviceKind::Mouse;
    info.numButtons = 5;
    info.setName(name);
    return addDevice(info);
}

DeviceId VirtualDeviceBackend::addTouchScreen(std::string_view name) noexcept {
    DeviceInfo info;
    info.kind = DeviceKind::Touch;
    info.setName(name);
    return addDevice(info);
}

DeviceId VirtualDeviceBackend::addGamepad(ControllerFamily family, std::string_view name,
                                          std::uint32_t capabilities) noexcept {
    DeviceInfo info;
    info.kind = DeviceKind::Gamepad;
    info.family = family;
    info.numAxes = kGamepadAxisCount;
    info.numButtons = kGamepadButtonCount;
    std::uint32_t caps = kCapRumble | kCapLed | kCapGyro | kCapAccelerometer;
    if (family == ControllerFamily::Xbox) {
        caps |= kCapTriggerRumble;
        caps &= ~(kCapLed | kCapGyro | kCapAccelerometer);
    }
    if (family == ControllerFamily::PlayStation) {
        caps |= kCapTouchpad | kCapAdaptiveTriggers | kCapPlayerLed;
        info.numTouchpads = 1;
    }
    info.capabilities = caps & capabilities;
    info.setName(name);
    return addDevice(info);
}

DeviceId VirtualDeviceBackend::addJoystick(JoystickKind kind, std::uint8_t axes,
                                           std::uint8_t buttons, std::uint8_t hats,
                                           std::string_view name) noexcept {
    DeviceInfo info;
    info.kind = DeviceKind::Joystick;
    info.joystickKind = kind;
    info.numAxes = axes > kMaxJoystickAxes ? kMaxJoystickAxes : axes;
    info.numButtons = buttons > kMaxJoystickButtons ? kMaxJoystickButtons : buttons;
    info.numHats = hats > kMaxJoystickHats ? kMaxJoystickHats : hats;
    info.capabilities = kCapRumble;
    info.setName(name);
    return addDevice(info);
}

void VirtualDeviceBackend::removeDevice(DeviceId device) noexcept {
    for (std::size_t i = 0; i < devices_.size(); ++i) {
        if (devices_[i].alive && devices_[i].info.id == device) {
            devices_[i].alive = false;
            Op op;
            op.type = OpType::Disconnect;
            op.deviceIndex = static_cast<std::uint16_t>(i);
            enqueue(op);
            return;
        }
    }
}

void VirtualDeviceBackend::raw(DeviceId device, RawEventType type, std::uint16_t code,
                               std::uint8_t flags, float v0, float v1, float v2,
                               std::uint32_t aux) noexcept {
    Op op;
    op.type = OpType::Raw;
    op.event.type = type;
    op.event.device = device;
    op.event.code = code;
    op.event.flags = flags;
    op.event.aux = aux;
    op.event.v[0] = v0;
    op.event.v[1] = v1;
    op.event.v[2] = v2;
    enqueue(op);
}

void VirtualDeviceBackend::key(DeviceId device, KeyCode k, bool down) noexcept {
    raw(device, RawEventType::Key, static_cast<std::uint16_t>(k), down ? 1 : 0);
}
void VirtualDeviceBackend::mouseMotion(DeviceId device, float dx, float dy) noexcept {
    raw(device, RawEventType::MouseMotion, 0, 0, dx, dy);
}
void VirtualDeviceBackend::mouseButton(DeviceId device, MouseButton button, bool down) noexcept {
    raw(device, RawEventType::MouseButton, static_cast<std::uint16_t>(button), down ? 1 : 0);
}
void VirtualDeviceBackend::mouseWheel(DeviceId device, float x, float y) noexcept {
    raw(device, RawEventType::MouseWheel, 0, 0, x, y);
}
void VirtualDeviceBackend::gamepadButton(DeviceId device, GamepadButton button, bool down) noexcept {
    raw(device, RawEventType::GamepadButton, static_cast<std::uint16_t>(button), down ? 1 : 0);
}
void VirtualDeviceBackend::gamepadAxis(DeviceId device, GamepadAxis axis, float value) noexcept {
    raw(device, RawEventType::GamepadAxis, static_cast<std::uint16_t>(axis), 0, value);
}
void VirtualDeviceBackend::gamepadSensor(DeviceId device, GamepadSensor sensor, cyskalyr::Vec3 value) noexcept {
    raw(device, RawEventType::GamepadSensor, static_cast<std::uint16_t>(sensor), 0, value.x,
        value.y, value.z);
}
void VirtualDeviceBackend::gamepadTouchpad(DeviceId device, std::uint8_t finger, bool down, float x,
                                           float y, float pressure) noexcept {
    raw(device, RawEventType::GamepadTouchpad, finger, down ? 1 : 0, x, y, pressure);
}
void VirtualDeviceBackend::joystickAxis(DeviceId device, std::uint8_t axis, float value) noexcept {
    raw(device, RawEventType::JoystickAxis, axis, 0, value);
}
void VirtualDeviceBackend::joystickButton(DeviceId device, std::uint8_t button, bool down) noexcept {
    raw(device, RawEventType::JoystickButton, button, down ? 1 : 0);
}
void VirtualDeviceBackend::joystickHat(DeviceId device, std::uint8_t hat, std::uint8_t mask) noexcept {
    raw(device, RawEventType::JoystickHat, hat, mask);
}
void VirtualDeviceBackend::touch(DeviceId device, TouchPhase phase, std::uint32_t fingerId, float x,
                                 float y, float pressure) noexcept {
    raw(device, RawEventType::Touch, 0, static_cast<std::uint8_t>(phase), x, y, pressure, fingerId);
}

VirtualDeviceBackend::VirtualDevice* VirtualDeviceBackend::findDevice(DeviceId device) noexcept {
    for (auto& d : devices_) {
        if (d.alive && d.info.id == device) {
            return &d;
        }
    }
    return nullptr;
}

const VirtualDeviceBackend::VirtualDevice*
VirtualDeviceBackend::findDevice(DeviceId device) const noexcept {
    return const_cast<VirtualDeviceBackend*>(this)->findDevice(device);
}

const VirtualDeviceBackend::HapticLog* VirtualDeviceBackend::haptics(DeviceId device) const noexcept {
    const VirtualDevice* d = findDevice(device);
    return d ? &d->haptics : nullptr;
}

Status VirtualDeviceBackend::setRumble(DeviceId device, const RumbleRequest& request) noexcept {
    VirtualDevice* d = findDevice(device);
    if (!d) {
        return Status{StatusCode::NotFound, "unknown virtual device"};
    }
    if (!d->info.hasCapability(kCapRumble)) {
        return Status{StatusCode::Unsupported, "device has no rumble motors"};
    }
    d->haptics.rumble = request;
    ++d->haptics.rumbleCount;
    return Status::ok();
}

Status VirtualDeviceBackend::setTriggerRumble(DeviceId device,
                                              const TriggerRumbleRequest& request) noexcept {
    VirtualDevice* d = findDevice(device);
    if (!d) {
        return Status{StatusCode::NotFound, "unknown virtual device"};
    }
    if (!d->info.hasCapability(kCapTriggerRumble)) {
        return Status{StatusCode::Unsupported, "device has no trigger motors"};
    }
    d->haptics.triggerRumble = request;
    ++d->haptics.triggerRumbleCount;
    return Status::ok();
}

Status VirtualDeviceBackend::setLed(DeviceId device, LedColor color) noexcept {
    VirtualDevice* d = findDevice(device);
    if (!d) {
        return Status{StatusCode::NotFound, "unknown virtual device"};
    }
    if (!d->info.hasCapability(kCapLed)) {
        return Status{StatusCode::Unsupported, "device has no LED"};
    }
    d->haptics.led = color;
    ++d->haptics.ledCount;
    return Status::ok();
}

Status VirtualDeviceBackend::setAdaptiveTriggers(DeviceId device, const AdaptiveTriggerEffect& left,
                                                 const AdaptiveTriggerEffect& right) noexcept {
    VirtualDevice* d = findDevice(device);
    if (!d) {
        return Status{StatusCode::NotFound, "unknown virtual device"};
    }
    if (!d->info.hasCapability(kCapAdaptiveTriggers)) {
        return Status{StatusCode::Unsupported, "device has no adaptive triggers"};
    }
    d->haptics.leftTrigger = left;
    d->haptics.rightTrigger = right;
    d->haptics.lastEffectPacket = encodeDualSenseTriggerEffects(left, right);
    ++d->haptics.adaptiveTriggerCount;
    return Status::ok();
}

Status VirtualDeviceBackend::setSensorsEnabled(DeviceId device, bool enabled) noexcept {
    VirtualDevice* d = findDevice(device);
    if (!d) {
        return Status{StatusCode::NotFound, "unknown virtual device"};
    }
    if (!d->info.hasCapability(kCapGyro) && !d->info.hasCapability(kCapAccelerometer)) {
        return Status{StatusCode::Unsupported, "device has no motion sensors"};
    }
    d->haptics.sensorsEnabled = enabled;
    return Status::ok();
}

} // namespace cypylor
