#pragma once

#include <array>
#include <initializer_list>
#include <span>
#include <string>
#include <optional>

#include "gate_store.hpp"

namespace camera_cpp::laptop {

// Настройки одних ворот, передаваемые на Pi: RGB, LAB-порог и роль.
struct GateColorOut {
    int id = 0;
    std::array<int, 3> rgb{0, 0, 0};
    std::string role = "unset";
    std::optional<GateLab> lab;
};

// Формирует JSON 5557: gates[].id/rgb/lab/role и legacy rgb для G1.
std::string build_gate_payload(std::span<const GateColorOut> gates);
inline std::string build_gate_payload(std::initializer_list<GateColorOut> gates) {
    return build_gate_payload(std::span<const GateColorOut>{gates.begin(), gates.size()});
}

// Издатель ворот (5557) и настроек камеры (5559) для Pi.
class GatePublisher {
public:
    GatePublisher() = default;
    ~GatePublisher();

    GatePublisher(const GatePublisher&) = delete;
    GatePublisher& operator=(const GatePublisher&) = delete;

    // Привязывает оба PUB-сокета; возвращает false при ошибке.
    bool bind(int colors_port = 5557, int cam_port = 5559);

    // Отправляет цвета ворот; false, если сокет не привязан или отправка неполная.
    bool publish_gates(std::span<const GateColorOut> gates);

    // Отправляет команду set с восемью контролами камеры.
    bool publish_cam_settings(const std::array<float, 8>& controls);

    // Закрывает сокеты и контекст; повторный вызов безопасен.
    void close();

    bool bound() const noexcept;

private:
    void* context_ = nullptr;
    void* colors_socket_ = nullptr;
    void* cam_socket_ = nullptr;
};

} // namespace camera_cpp::laptop
