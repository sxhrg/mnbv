#include "hola/media/card_ingest.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;
using namespace hola;
using namespace hola::media;

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << std::endl;
        std::exit(1);
    }
}

void push_u16_le(std::vector<u8>& bytes, u16 value) {
    bytes.push_back(static_cast<u8>(value & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFFu));
}

void push_u32_le(std::vector<u8>& bytes, u32 value) {
    bytes.push_back(static_cast<u8>(value & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 8) & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 16) & 0xFFu));
    bytes.push_back(static_cast<u8>((value >> 24) & 0xFFu));
}

void push_str(std::vector<u8>& bytes, const char* value) {
    while (*value) {
        bytes.push_back(static_cast<u8>(*value++));
    }
}

std::vector<u8> build_wav(u16 channels, u32 sample_rate, u16 bits_per_sample, u32 samples) {
    const u16 block_align = static_cast<u16>(channels * (bits_per_sample / 8u));
    const u32 data_size = samples * block_align;
    const u32 riff_size = 4u + (8u + 16u) + (8u + data_size);

    std::vector<u8> wav;
    push_str(wav, "RIFF");
    push_u32_le(wav, riff_size);
    push_str(wav, "WAVE");
    push_str(wav, "fmt ");
    push_u32_le(wav, 16u);
    push_u16_le(wav, 1u);
    push_u16_le(wav, channels);
    push_u32_le(wav, sample_rate);
    push_u32_le(wav, sample_rate * block_align);
    push_u16_le(wav, block_align);
    push_u16_le(wav, bits_per_sample);
    push_str(wav, "data");
    push_u32_le(wav, data_size);
    wav.resize(wav.size() + data_size, 0u);
    return wav;
}

void write_binary(const fs::path& path, const std::vector<u8>& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    require(out.is_open(), "failed to open fixture");
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    require(out.good(), "failed to write fixture");
}

} // namespace

int main() {
    const fs::path root = fs::temp_directory_path() / "hola_card_ingest_source_stability_check";
    std::error_code ec;
    fs::remove_all(root, ec);

    const fs::path source_root = root / "source_card";
    write_binary(source_root / "AUDIO" / "TAKE2001.WAV", build_wav(2, 48000, 16, 48000));
    write_binary(source_root / "AUDIO" / "TAKE2002.WAV", build_wav(2, 48000, 16, 48000));

    CardCloneTarget target;
    target.root_path = (root / "clones").string();
    target.folder_name = "INGEST_SOURCE_CHANGE";
    target.label = "PRIMARY";
    target.primary = true;

    CardIngestRequest request;
    request.source_root = source_root.string();
    request.ingest_name = "INGEST_SOURCE_CHANGE";
    request.copy_block_bytes = 4096;
    request.clone_targets.push_back(target);

    bool mutated_source = false;
    Signal<CardIngestProgress> progress;
    progress.connect([&](const CardIngestProgress& state) {
        if (!mutated_source &&
            state.stage == CardIngestStage::Copying &&
            state.file_index >= 1 &&
            state.bytes_done > 0) {
            mutated_source = true;
            write_binary(source_root / "AUDIO" / "TAKE_LATE.WAV", build_wav(1, 48000, 16, 12000));
        }
    });

    auto run_result = CardIngest::run(request, nullptr, &progress, nullptr);
    require(mutated_source, "source was not mutated during copy");
    require(!run_result.ok(), "source mutation should fail ingest");
    require(run_result.error().code() == StatusCode::FailedPrecondition, "unexpected status code");
    require(!fs::exists(root / "clones" / "INGEST_SOURCE_CHANGE"), "clone root was not rolled back");

    fs::remove_all(root, ec);
    std::cout << "source_stability_check_ok" << std::endl;
    return 0;
}
