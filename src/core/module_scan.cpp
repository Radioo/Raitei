#include "module_scan.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <optional>
#include <span>
#include <string>

namespace raitei {

namespace {

std::span<const std::uint8_t> image_of(HMODULE module) {
    const auto* base = reinterpret_cast<const std::uint8_t*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    return {base, nt->OptionalHeader.SizeOfImage};
}

const std::uint8_t* find_text(std::span<const std::uint8_t> image, std::string_view text) {
    const std::string needle(text.data(), text.size() + 1);
    const auto chars = std::span(reinterpret_cast<const char*>(image.data()), image.size());
    const auto found = std::search(chars.begin(), chars.end(), std::boyer_moore_searcher(needle.begin(), needle.end()));
    if (found == chars.end()) {
        return nullptr;
    }
    return image.data() + (found - chars.begin());
}

#if defined(_M_X64)

constexpr std::uint8_t rex_w = 0x48;
constexpr std::uint8_t rex_wr = 0x4C;
constexpr std::uint8_t lea_opcode = 0x8D;
constexpr std::uint8_t modrm_rip_mask = 0xC7;
constexpr std::uint8_t modrm_rip_relative = 0x05;
constexpr std::size_t lea_length = 7;
constexpr std::size_t lea_displacement_offset = 3;
constexpr std::uint8_t unwind_flag_chain_info = 0x4;
constexpr std::size_t unwind_flags_shift = 3;
constexpr std::size_t unwind_header_size = 4;
constexpr std::size_t unwind_code_size = 2;

const RUNTIME_FUNCTION* primary_entry(const RUNTIME_FUNCTION* entry, DWORD64 image_base) {
    for (;;) {
        const auto* unwind = reinterpret_cast<const std::uint8_t*>(image_base + entry->UnwindData);
        if (((unwind[0] >> unwind_flags_shift) & unwind_flag_chain_info) == 0) {
            return entry;
        }
        const std::size_t codes = (static_cast<std::size_t>(unwind[2]) + 1) & ~std::size_t{1};
        entry = reinterpret_cast<const RUNTIME_FUNCTION*>(unwind + unwind_header_size + codes * unwind_code_size);
    }
}

void* function_referencing(std::span<const std::uint8_t> image, const std::uint8_t* target) {
    for (std::size_t offset = 0; offset + lea_length <= image.size(); ++offset) {
        const auto* instruction = image.data() + offset;
        if ((instruction[0] != rex_w && instruction[0] != rex_wr) || instruction[1] != lea_opcode ||
            (instruction[2] & modrm_rip_mask) != modrm_rip_relative) {
            continue;
        }
        std::int32_t displacement = 0;
        std::memcpy(&displacement, instruction + lea_displacement_offset, sizeof displacement);
        if (instruction + lea_length + displacement != target) {
            continue;
        }

        DWORD64 image_base = 0;
        const auto* entry = RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(instruction), &image_base, nullptr);
        if (entry == nullptr) {
            continue;
        }
        return reinterpret_cast<void*>(image_base + primary_entry(entry, image_base)->BeginAddress);
    }
    return nullptr;
}

#elif defined(_M_IX86)

constexpr std::uint8_t push_imm32_opcode = 0x68;
constexpr WORD relocation_type_shift = 12;
constexpr WORD relocation_offset_mask = 0x0FFF;

const IMAGE_SECTION_HEADER* section_of(const IMAGE_NT_HEADERS* nt, std::uint32_t rva) {
    const auto* section = IMAGE_FIRST_SECTION(nt);
    for (WORD index = 0; index < nt->FileHeader.NumberOfSections; ++index, ++section) {
        if (rva >= section->VirtualAddress && rva < section->VirtualAddress + section->Misc.VirtualSize) {
            return section;
        }
    }
    return nullptr;
}

bool is_code(const IMAGE_NT_HEADERS* nt, std::uint32_t rva) {
    const auto* section = section_of(nt, rva);
    return section != nullptr && (section->Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
}

template <typename Visit>
void for_each_relocated_pointer(std::span<const std::uint8_t> image, const IMAGE_NT_HEADERS* nt, Visit visit) {
    const auto& directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    std::uint32_t offset = 0;
    while (offset + sizeof(IMAGE_BASE_RELOCATION) <= directory.Size) {
        const auto* block = reinterpret_cast<const IMAGE_BASE_RELOCATION*>(image.data() + directory.VirtualAddress + offset);
        if (block->SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION)) {
            return;
        }
        const auto* entries = reinterpret_cast<const WORD*>(block + 1);
        const auto count = (block->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(WORD);
        for (std::size_t index = 0; index < count; ++index) {
            if ((entries[index] >> relocation_type_shift) != IMAGE_REL_BASED_HIGHLOW) {
                continue;
            }
            const std::uint32_t slot = block->VirtualAddress + (entries[index] & relocation_offset_mask);
            std::uint32_t pointer = 0;
            std::memcpy(&pointer, image.data() + slot, sizeof pointer);
            visit(slot, pointer);
        }
        offset += block->SizeOfBlock;
    }
}

void* function_referencing(std::span<const std::uint8_t> image, const std::uint8_t* target) {
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(image.data() + reinterpret_cast<const IMAGE_DOS_HEADER*>(image.data())->e_lfanew);
    const auto base = reinterpret_cast<std::uint32_t>(image.data());
    const auto target_address = reinterpret_cast<std::uint32_t>(target);

    std::optional<std::uint32_t> push;
    for_each_relocated_pointer(image, nt, [&](std::uint32_t slot, std::uint32_t pointer) {
        if (!push && pointer == target_address && slot > 0 && is_code(nt, slot) && image[slot - 1] == push_imm32_opcode) {
            push = slot - 1;
        }
    });
    if (!push) {
        return nullptr;
    }

    std::optional<std::uint32_t> start;
    for_each_relocated_pointer(image, nt, [&](std::uint32_t slot, std::uint32_t pointer) {
        const auto rva = pointer - base;
        if (pointer < base || rva > *push || is_code(nt, slot) || !is_code(nt, rva) || (start && rva <= *start)) {
            return;
        }
        start = rva;
    });
    return start ? const_cast<std::uint8_t*>(image.data() + *start) : nullptr;
}

#endif

}

void* find_function_referencing(HMODULE module, std::string_view text) {
    const auto image = image_of(module);
    const auto* target = find_text(image, text);
    return target == nullptr ? nullptr : function_referencing(image, target);
}

}
