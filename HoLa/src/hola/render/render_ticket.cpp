// hola/render/render_ticket.cpp
#include "hola/render/render_ticket.h"

namespace hola {

TicketState RenderTicket::state() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

bool RenderTicket::has_result() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_ == TicketState::Finished && result_.has_value();
}

std::any RenderTicket::result() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return result_;
}

void RenderTicket::wait() {
    std::unique_lock<std::mutex> lock(mutex_);
    cv_.wait(lock, [this] {
        return state_ == TicketState::Finished ||
               state_ == TicketState::Cancelled ||
               state_ == TicketState::Error;
    });
}

void RenderTicket::cancel() {
    cancel_token_->cancel();
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ == TicketState::Pending || state_ == TicketState::Running) {
        state_ = TicketState::Cancelled;
    }
    cv_.notify_all();
}

void RenderTicket::start() {
    std::lock_guard<std::mutex> lock(mutex_);
    state_ = TicketState::Running;
}

void RenderTicket::finish(std::any result) {
    Callback cb;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ == TicketState::Cancelled) return;
        result_ = std::move(result);
        state_ = TicketState::Finished;
        cb = callback_;
    }
    cv_.notify_all();
    if (cb) cb(shared_from_this());
}

void RenderTicket::finish_with_error(const std::string& error) {
    Callback cb;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        error_ = error;
        state_ = TicketState::Error;
        cb = callback_;
    }
    cv_.notify_all();
    if (cb) cb(shared_from_this());
}

std::string RenderTicket::error_message() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return error_;
}

} // namespace hola
