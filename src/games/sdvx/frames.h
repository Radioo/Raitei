#pragma once

#include "core/tunnel.h"

#include <cstddef>
#include <cstdint>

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

struct FrameLayout {
    std::size_t intro_global_endpoint;
    std::size_t intro_local_endpoint;
    std::size_t intro_frame_size;
    KeyExtension key_extension;
};

constexpr FrameLayout nabla_frames{
    .intro_global_endpoint = 256, .intro_local_endpoint = 264, .intro_frame_size = 272, .key_extension = KeyExtension::zero};
constexpr FrameLayout booth_frames{
    .intro_global_endpoint = 124, .intro_local_endpoint = 132, .intro_frame_size = 140, .key_extension = KeyExtension::sign};

std::uint64_t session_key(std::uint32_t network_order, const FrameLayout& frames);
int deliver(const Received& received, std::uint8_t* buffer, int capacity, std::uint64_t key, const FrameLayout& frames);

}
