#pragma once

namespace hola::audio::internal {

inline constexpr char kAudioSessionIdentityGraphMissingMediaSourceMessage[] =
    "Audio session identity graph media reference mapping points to a missing media source";

inline constexpr char kAudioSessionIdentityGraphAmbiguousMediaSourceMappingMessage[] =
    "Audio session identity graph media reference mapping is ambiguous";

inline constexpr char kAudioSessionIdentityGraphMissingFormalMediaSourcesMessage[] =
    "Audio session identity graph must include media sources for formal media references";

inline constexpr char kAudioSessionIdentityGraphOrphanMediaSourceMessage[] =
    "Audio session identity graph contains a declared media source that is not used by any media "
    "reference mapping";

} // namespace hola::audio::internal
