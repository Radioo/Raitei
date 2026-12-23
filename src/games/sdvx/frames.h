#pragma once

#include "core/tunnel.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace raitei {

constexpr int nothing_received = 0;
constexpr int disconnected = -2;
constexpr std::size_t frame_header_size = 16;
constexpr std::uint16_t joiner_intro_type = 3;
constexpr std::uint16_t peer_info_type = 4;
constexpr std::size_t intro_endpoint_size = 8;

enum class KeyExtension {
    zero,
    sign,
};

struct IntroLayout {
    std::size_t global_endpoint;
    std::size_t local_endpoint;
    std::size_t frame_size;
};

struct FrameLayout {
    std::span<const IntroLayout> intros;
    KeyExtension key_extension;
};

constexpr IntroLayout booth_intro{.global_endpoint = 124, .local_endpoint = 132, .frame_size = 140};
constexpr IntroLayout infinite_infection_to_heavenly_haven_intro{.global_endpoint = 144, .local_endpoint = 152, .frame_size = 160};
constexpr IntroLayout vivid_wave_intro{.global_endpoint = 148, .local_endpoint = 156, .frame_size = 164};
constexpr IntroLayout exceed_gear_intro{.global_endpoint = 180, .local_endpoint = 188, .frame_size = 196};
constexpr IntroLayout nabla_intro{.global_endpoint = 256, .local_endpoint = 264, .frame_size = 272};

inline constexpr std::array x64_intros{vivid_wave_intro, exceed_gear_intro, nabla_intro};
inline constexpr std::array x86_intros{booth_intro, infinite_infection_to_heavenly_haven_intro};

constexpr FrameLayout x64_frames{.intros = x64_intros, .key_extension = KeyExtension::zero};
constexpr FrameLayout x86_frames{.intros = x86_intros, .key_extension = KeyExtension::sign};

std::uint64_t session_key(std::uint32_t network_order, const FrameLayout& frames);
int deliver(const Received& received, std::uint8_t* buffer, int capacity, std::uint64_t key, const FrameLayout& frames);

}
