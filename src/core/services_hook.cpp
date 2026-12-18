#include "services_hook.h"

#include "module_scan.h"

#include <windows.h>

#include <safetyhook.hpp>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

namespace raitei {

namespace {

struct Avs {
    std::wstring_view ea3_module;
    std::wstring_view core_module;
    const char* property_node_refer_export;
};

constexpr std::array avs_builds{
    Avs{L"avs2-ea3.dll", L"avs2-core.dll", "XCgsqzn00000af"},
    Avs{L"libavs-win32-ea3.dll", L"libavs-win32.dll", "XCd229cc000009"},
    Avs{L"libavs-win32-ea3.dll", L"libavs-win32.dll", "XCnbrep70000af"},
};

constexpr std::string_view receiver_log_string = "services: no url.";
constexpr const char* raitei_url_path = "raitei/url";
constexpr int property_type_str = 11;
constexpr std::size_t url_capacity = 512;

using PropertyNodeRefer = int (*)(void* property, void* node, const char* path, int type, void* out, std::uint32_t size);

safetyhook::InlineHook receiver_hook;
PropertyNodeRefer property_node_refer = nullptr;
SignalingClient* signaling = nullptr;

std::intptr_t services_receiver(void* context, void* services) {
    std::array<char, url_capacity> url{};
    if (services != nullptr &&
        property_node_refer(nullptr, services, raitei_url_path, property_type_str, url.data(), static_cast<std::uint32_t>(url.size())) > 0) {
        spdlog::info("services.get sent signaling at {}", url.data());
        signaling->connect(url.data());
    } else {
        spdlog::warn("services.get has no <raitei><url>, online matching stays off");
    }
    return receiver_hook.call<std::intptr_t>(context, services);
}

}

bool install_services_hook(SignalingClient& target_signaling) {
    const auto loaded = std::ranges::find_if(avs_builds, [](const Avs& avs) {
        const HMODULE core = GetModuleHandleW(avs.core_module.data());
        return GetModuleHandleW(avs.ea3_module.data()) != nullptr && core != nullptr &&
               GetProcAddress(core, avs.property_node_refer_export) != nullptr;
    });
    if (loaded == avs_builds.end()) {
        spdlog::error("no supported AVS build is loaded");
        return false;
    }
    const HMODULE ea3 = GetModuleHandleW(loaded->ea3_module.data());
    const HMODULE core = GetModuleHandleW(loaded->core_module.data());

    property_node_refer = reinterpret_cast<PropertyNodeRefer>(GetProcAddress(core, loaded->property_node_refer_export));

    void* receiver = find_function_referencing(ea3, receiver_log_string);
    if (receiver == nullptr) {
        spdlog::error("services.get receiver not found in the AVS ea3 module");
        return false;
    }

    auto created = safetyhook::InlineHook::create(receiver, reinterpret_cast<void*>(&services_receiver));
    if (!created) {
        spdlog::error("hooking the services.get receiver failed");
        return false;
    }
    receiver_hook = std::move(*created);
    signaling = &target_signaling;
    return true;
}

}
