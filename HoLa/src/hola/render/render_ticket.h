// hola/render/render_ticket.h - 异步渲染票据
// 借鉴 Olive RenderTicket: Future/Promise 模式
// 请求方创建 ticket -> 渲染线程处理 -> 完成后通知
#pragma once

#include "hola/core/types.h"
#include "hola/core/time_range.h"
#include "hola/core/cancel_token.h"
#include "hola/node/node.h"
#include <mutex>
#include <condition_variable>
#include <any>
#include <functional>

namespace hola {

enum class TicketState : i32 {
    Pending,
    Running,
    Finished,
    Cancelled,
    Error,
};

// ---- 渲染参数 ----
struct RenderVideoParams {
    Node*       node = nullptr;     // 渲染入口节点
    Rational    time;               // 渲染时间点
    TimeRange   range;              // 渲染时间范围
    VideoParams video;              // 输出视频参数
};

struct RenderAudioParams {
    Node*       node = nullptr;
    TimeRange   range;
    AudioParams audio;
};

// ---- RenderTicket ----
class RenderTicket : public std::enable_shared_from_this<RenderTicket> {
public:
    RenderTicket() = default;

    // 状态
    TicketState state() const;
    bool is_running() const { return state() == TicketState::Running; }
    bool is_finished() const { return state() == TicketState::Finished; }
    bool is_cancelled() const { return state() == TicketState::Cancelled; }

    // 结果
    bool has_result() const;
    std::any result() const;

    // 阻塞等待完成
    void wait();

    // 取消
    void cancel();
    CancelTokenPtr cancel_token() const { return cancel_token_; }

    // 渲染线程调用
    void start();
    void finish(std::any result);
    void finish_with_error(const std::string& error);

    // 完成回调（在渲染线程调用）
    using Callback = std::function<void(TicketPtr)>;
    void set_callback(Callback cb) { callback_ = std::move(cb); }

    // 参数
    void set_video_params(const RenderVideoParams& p) { video_params_ = p; }
    void set_audio_params(const RenderAudioParams& p) { audio_params_ = p; }
    const RenderVideoParams& video_params() const { return video_params_; }
    const RenderAudioParams& audio_params() const { return audio_params_; }

    std::string error_message() const;

private:
    mutable std::mutex          mutex_;
    std::condition_variable     cv_;
    TicketState                 state_ = TicketState::Pending;
    std::any                    result_;
    std::string                 error_;
    CancelTokenPtr              cancel_token_ = std::make_shared<CancelToken>();
    Callback                    callback_;
    RenderVideoParams           video_params_;
    RenderAudioParams           audio_params_;
};

} // namespace hola
