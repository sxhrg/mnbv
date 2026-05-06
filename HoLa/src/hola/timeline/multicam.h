// hola/timeline/multicam.h - 多机位编辑
// 对标 Premiere Pro 多机位功能：
// - 同步多个角度（音频波形/时间码/标记）
// - 实时切换角度
// - 多机位监视器（网格预览）
#pragma once

#include "hola/timeline/timeline.h"
#include "hola/timeline/sequence.h"
#include "hola/core/types.h"
#include <vector>
#include <memory>
#include <string>

namespace hola {

// ---- 同步方式 ----
enum class SyncMethod : i32 {
    Timecode,       // 时间码同步
    AudioWaveform,  // 音频波形同步
    Marker,         // 标记同步
    Manual,         // 手动对齐
};

// ---- 多机位角度 ----
struct CameraAngle {
    std::string             name;           // 角度名称（如 "Camera A"）
    std::string             media_path;     // 媒体文件路径
    Rational                sync_offset;    // 同步偏移量
    i32                     angle_index = 0;
    bool                    enabled = true;
    // 音频设置
    bool                    use_audio = false;  // 是否使用此角度的音频
};

// ---- 多机位切换点 ----
struct MulticamCut {
    Rational    time;           // 切换时间点
    i32         angle_index;    // 切换到的角度索引
};

// ---- 多机位片段节点 ----
class MulticamClipNode : public ClipNode {
public:
    MulticamClipNode();

    std::string id()       const override { return "hola.multicam_clip"; }
    std::string name()     const override { return "Multicam"; }
    std::string category() const override { return "Timeline"; }
    NodePtr     copy()     const override;

    // 角度管理
    void add_angle(CameraAngle angle);
    void remove_angle(i32 index);
    const std::vector<CameraAngle>& angles() const { return angles_; }
    i32 angle_count() const { return static_cast<i32>(angles_.size()); }

    // 当前活动角度
    i32 active_angle() const { return active_angle_; }
    void set_active_angle(i32 index);

    // 音频源角度（可以和视频角度不同）
    i32 audio_angle() const { return audio_angle_; }
    void set_audio_angle(i32 index);

    // 切换点管理
    void add_cut(const Rational& time, i32 angle_index);
    void remove_cut(const Rational& time);
    const std::vector<MulticamCut>& cuts() const { return cuts_; }

    // 在指定时间获取活动角度
    i32 angle_at(const Rational& time) const;

    // 渲染
    void value(const NodeValueTable& input_values,
               const NodeGlobals& globals,
               NodeValueTable& output) const override;

    Rational adjust_input_time(const Rational& time) const override;

private:
    std::vector<CameraAngle>    angles_;
    std::vector<MulticamCut>    cuts_;
    i32                         active_angle_ = 0;
    i32                         audio_angle_ = 0;
};

// ---- 多机位源（同步前的原始素材集合）----
class MulticamSource {
public:
    MulticamSource();
    ~MulticamSource();

    void set_name(const std::string& n) { name_ = n; }
    const std::string& name() const { return name_; }

    // 添加角度
    void add_angle(CameraAngle angle);
    void remove_angle(i32 index);
    const std::vector<CameraAngle>& angles() const { return angles_; }

    // 同步
    void set_sync_method(SyncMethod method) { sync_method_ = method; }
    SyncMethod sync_method() const { return sync_method_; }

    // 执行同步（计算各角度的 sync_offset）
    bool synchronize();

    // 从同步后的源创建多机位片段
    std::shared_ptr<MulticamClipNode> create_multicam_clip() const;

    // 总时长（所有角度中最长的）
    Rational total_duration() const;

    // 帧率（取第一个角度的帧率，或手动设置）
    Rational frame_rate() const { return frame_rate_; }
    void set_frame_rate(const Rational& fps) { frame_rate_ = fps; }

private:
    // 音频波形同步（互相关算法）
    Rational sync_by_audio_waveform(i32 ref_angle, i32 target_angle);

    std::string             name_ = "Multicam Source";
    std::vector<CameraAngle> angles_;
    SyncMethod              sync_method_ = SyncMethod::Timecode;
    Rational                frame_rate_{24, 1};
};

// ---- 多机位编辑器 ----
class MulticamEditor {
public:
    MulticamEditor();

    // 设置当前编辑的多机位片段
    void set_clip(MulticamClipNode* clip);
    MulticamClipNode* clip() const { return clip_; }

    // 实时切换（录制模式）
    void start_recording();
    void stop_recording();
    bool is_recording() const { return recording_; }

    // 在当前播放头位置切换角度
    void switch_angle(i32 angle_index, const Rational& time);

    // 将多机位片段展平为普通片段（每个切换点变成独立片段）
    std::vector<std::shared_ptr<ClipNode>> flatten() const;

    // 信号
    Signal<i32> angle_switched;     // 角度切换时发出

private:
    MulticamClipNode*   clip_ = nullptr;
    bool                recording_ = false;
    i32                 recording_angle_ = 0;
};

} // namespace hola
