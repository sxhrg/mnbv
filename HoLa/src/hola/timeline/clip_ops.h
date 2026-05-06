#pragma once

#include "hola/timeline/asset_ingest.h"
#include "hola/timeline/sequence.h"

#include <string_view>

namespace hola {

Result<void> insert_clip(Sequence& sequence,
                         i32 track_index,
                         const Rational& in_point,
                         const Rational& duration,
                         std::string_view media_path);
Result<void> insert_clip(Sequence& sequence,
                         TrackNode::Type track_type,
                         i32 track_index,
                         const Rational& in_point,
                         const Rational& duration,
                         std::string_view media_path);

Result<void> overwrite_clip(Sequence& sequence,
                            i32 track_index,
                            const Rational& in_point,
                            const Rational& duration,
                            std::string_view media_path);
Result<void> overwrite_clip(Sequence& sequence,
                            TrackNode::Type track_type,
                            i32 track_index,
                            const Rational& in_point,
                            const Rational& duration,
                            std::string_view media_path);

Result<void> replace_clip(Sequence& sequence,
                          i32 track_index,
                          i32 clip_index,
                          std::string_view media_path,
                          const Rational& media_in);
Result<void> replace_clip(Sequence& sequence,
                          TrackNode::Type track_type,
                          i32 track_index,
                          i32 clip_index,
                          std::string_view media_path,
                          const Rational& media_in);

Result<void> replace_ingress_clip(Sequence& sequence,
                                  i32 track_index,
                                  i32 clip_index,
                                  const timeline::PlacementItem& item,
                                  std::string_view resolved_media_path = {},
                                  std::string_view sequence_version_id = {},
                                  std::string_view ingress_route = {});
Result<void> replace_ingress_clip(Sequence& sequence,
                                  TrackNode::Type track_type,
                                  i32 track_index,
                                  i32 clip_index,
                                  const timeline::PlacementItem& item,
                                  std::string_view resolved_media_path = {},
                                  std::string_view sequence_version_id = {},
                                  std::string_view ingress_route = {});

Result<void> replace_clip_match_frame(Sequence& sequence,
                                      i32 track_index,
                                      i32 clip_index,
                                      const Rational& playhead_time,
                                      std::string_view media_path,
                                      const Rational& source_match_time);
Result<void> replace_clip_match_frame(Sequence& sequence,
                                      TrackNode::Type track_type,
                                      i32 track_index,
                                      i32 clip_index,
                                      const Rational& playhead_time,
                                      std::string_view media_path,
                                      const Rational& source_match_time);

Result<void> ripple_delete(Sequence& sequence, i32 track_index, i32 clip_index);
Result<void> ripple_delete(Sequence& sequence,
                           TrackNode::Type track_type,
                           i32 track_index,
                           i32 clip_index);

Result<void> lift_clip(Sequence& sequence, i32 track_index, i32 clip_index);
Result<void> lift_clip(Sequence& sequence,
                       TrackNode::Type track_type,
                       i32 track_index,
                       i32 clip_index);

Result<void> split_clip(Sequence& sequence,
                        i32 track_index,
                        i32 clip_index,
                        const Rational& split_time);
Result<void> split_clip(Sequence& sequence,
                        TrackNode::Type track_type,
                        i32 track_index,
                        i32 clip_index,
                        const Rational& split_time);

Result<void> trim_in(Sequence& sequence,
                     i32 track_index,
                     i32 clip_index,
                     const Rational& boundary_time,
                     bool ripple);
Result<void> trim_in(Sequence& sequence,
                     TrackNode::Type track_type,
                     i32 track_index,
                     i32 clip_index,
                     const Rational& boundary_time,
                     bool ripple);

Result<void> trim_out(Sequence& sequence,
                      i32 track_index,
                      i32 clip_index,
                      const Rational& boundary_time,
                      bool ripple);
Result<void> trim_out(Sequence& sequence,
                      TrackNode::Type track_type,
                      i32 track_index,
                      i32 clip_index,
                      const Rational& boundary_time,
                      bool ripple);

Result<void> move_clip(Sequence& sequence,
                       i32 source_track_index,
                       i32 clip_index,
                       i32 destination_track_index,
                       const Rational& new_position);
Result<void> move_clip(Sequence& sequence,
                       TrackNode::Type track_type,
                       i32 source_track_index,
                       i32 clip_index,
                       i32 destination_track_index,
                       const Rational& new_position);

Result<void> slip_clip(Sequence& sequence,
                       i32 track_index,
                       i32 clip_index,
                       const Rational& offset);
Result<void> slip_clip(Sequence& sequence,
                       TrackNode::Type track_type,
                       i32 track_index,
                       i32 clip_index,
                       const Rational& offset);

Result<void> slide_clip(Sequence& sequence,
                        i32 track_index,
                        i32 clip_index,
                        const Rational& offset);
Result<void> slide_clip(Sequence& sequence,
                        TrackNode::Type track_type,
                        i32 track_index,
                        i32 clip_index,
                        const Rational& offset);

Result<void> roll_edit(Sequence& sequence,
                       i32 track_index,
                       i32 left_clip_index,
                       const Rational& new_boundary_time);
Result<void> roll_edit(Sequence& sequence,
                       TrackNode::Type track_type,
                       i32 track_index,
                       i32 left_clip_index,
                       const Rational& new_boundary_time);

Result<void> extend_edit_to_playhead(Sequence& sequence,
                                     i32 track_index,
                                     const Rational& playhead_time);
Result<void> extend_edit_to_playhead(Sequence& sequence,
                                     TrackNode::Type track_type,
                                     i32 track_index,
                                     const Rational& playhead_time);

Rational sequence_duration(const Sequence& sequence);

i32 find_clip_at(const Sequence& sequence, i32 track_index, const Rational& time);
i32 find_clip_at(const Sequence& sequence,
                 TrackNode::Type track_type,
                 i32 track_index,
                 const Rational& time);

Rational snap_to_edit(const Sequence& sequence,
                      const Rational& time,
                      const Rational& threshold);

bool has_overlaps(const Sequence& sequence, i32 track_index);
bool has_overlaps(const Sequence& sequence,
                  TrackNode::Type track_type,
                  i32 track_index);

} // namespace hola
