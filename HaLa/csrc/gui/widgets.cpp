#include "widgets.hpp"
#include <algorithm>

namespace hala {
namespace gui {

// Widget implementation
Widget::Widget()
    : bounds_(0, 0, 100, 30)
    , visible_(true)
    , enabled_(true)
    , hovered_(false)
    , focused_(false)
    , parent_(nullptr) {
}

Widget::~Widget() {
    for (auto child : children_) {
        child->parent_ = nullptr;
    }
}

void Widget::setPosition(float x, float y) {
    bounds_.x = x;
    bounds_.y = y;
}

void Widget::setSize(float width, float height) {
    bounds_.width = width;
    bounds_.height = height;
    onResize(width, height);
}

void Widget::setBounds(const Rect& bounds) {
    bounds_ = bounds;
    onResize(bounds.width, bounds.height);
}

void Widget::setParent(Widget* parent) {
    if (parent_) {
        parent_->removeChild(this);
    }
    parent_ = parent;
    if (parent_) {
        parent_->addChild(this);
    }
}

void Widget::addChild(Widget* child) {
    if (child && std::find(children_.begin(), children_.end(), child) == children_.end()) {
        children_.push_back(child);
        child->parent_ = this;
    }
}

void Widget::removeChild(Widget* child) {
    auto it = std::find(children_.begin(), children_.end(), child);
    if (it != children_.end()) {
        (*it)->parent_ = nullptr;
        children_.erase(it);
    }
}

bool Widget::containsPoint(float x, float y) const {
    return x >= bounds_.x && x < bounds_.x + bounds_.width &&
           y >= bounds_.y && y < bounds_.y + bounds_.height;
}

// Button implementation
Button::Button(const std::wstring& text)
    : text_(text)
    , bgColor_(Color::fromRGB(70, 130, 180))
    , textColor_(Color::fromRGB(255, 255, 255))
    , hoverColor_(Color::fromRGB(100, 149, 237))
    , pressedColor_(Color::fromRGB(65, 105, 225))
    , pressed_(false) {
}

void Button::draw(Renderer* renderer) {
    if (!visible_) return;

    Color currentColor = bgColor_;
    if (!enabled_) {
        currentColor = Color::fromRGB(128, 128, 128);
    } else if (pressed_) {
        currentColor = pressedColor_;
    } else if (hovered_) {
        currentColor = hoverColor_;
    }

    auto brush = renderer->createSolidBrush(currentColor);
    renderer->fillRoundedRectangle(bounds_, 4, 4, brush.get());

    auto borderBrush = renderer->createSolidBrush(Color::fromRGB(50, 50, 50));
    renderer->drawRoundedRectangle(bounds_, 4, 4, borderBrush.get(), 1);

    auto font = renderer->createFont(L"Segoe UI", 14);
    auto textBrush = renderer->createSolidBrush(textColor_);
    renderer->drawText(text_, bounds_, font.get(), textBrush.get(),
                       DWRITE_TEXT_ALIGNMENT_CENTER,
                       DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
}

void Button::onMouseDown(const MouseEvent& e) {
    if (enabled_ && e.button == MouseButton::Left) {
        pressed_ = true;
    }
}

void Button::onMouseUp(const MouseEvent& e) {
    if (enabled_ && pressed_ && e.button == MouseButton::Left) {
        pressed_ = false;
        if (onClickCallback_) {
            onClickCallback_();
        }
    }
}

// Label implementation
Label::Label(const std::wstring& text)
    : text_(text)
    , textColor_(Color::fromRGB(0, 0, 0))
    , fontSize_(14)
    , halign_(DWRITE_TEXT_ALIGNMENT_LEADING)
    , valign_(DWRITE_PARAGRAPH_ALIGNMENT_NEAR) {
}

void Label::draw(Renderer* renderer) {
    if (!visible_) return;

    auto font = renderer->createFont(L"Segoe UI", fontSize_);
    auto brush = renderer->createSolidBrush(textColor_);
    renderer->drawText(text_, bounds_, font.get(), brush.get(), halign_, valign_);
}

// TextBox implementation
TextBox::TextBox(const std::wstring& text)
    : text_(text)
    , textColor_(Color::fromRGB(0, 0, 0))
    , bgColor_(Color::fromRGB(255, 255, 255))
    , borderColor_(Color::fromRGB(128, 128, 128))
    , readOnly_(false)
    , cursorPos_(0)
    , cursorBlinkTime_(0) {
}

void TextBox::setText(const std::wstring& text) {
    text_ = text;
    cursorPos_ = std::min(cursorPos_, static_cast<int>(text_.length()));
    if (onTextChangedCallback_) {
        onTextChangedCallback_(text_);
    }
}

void TextBox::draw(Renderer* renderer) {
    if (!visible_) return;

    auto bgBrush = renderer->createSolidBrush(bgColor_);
    renderer->fillRectangle(bounds_, bgBrush.get());

    Color borderCol = focused_ ? Color::fromRGB(70, 130, 180) : borderColor_;
    auto borderBrush = renderer->createSolidBrush(borderCol);
    renderer->drawRectangle(bounds_, borderBrush.get(), focused_ ? 2 : 1);

    Rect textRect(bounds_.x + 5, bounds_.y, bounds_.width - 10, bounds_.height);

    if (text_.empty() && !focused_) {
        auto placeholderBrush = renderer->createSolidBrush(Color::fromRGB(160, 160, 160));
        auto font = renderer->createFont(L"Segoe UI", 14);
        renderer->drawText(placeholder_, textRect, font.get(), placeholderBrush.get(),
                           DWRITE_TEXT_ALIGNMENT_LEADING,
                           DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    } else {
        auto textBrush = renderer->createSolidBrush(textColor_);
        auto font = renderer->createFont(L"Segoe UI", 14);
        renderer->drawText(text_, textRect, font.get(), textBrush.get(),
                           DWRITE_TEXT_ALIGNMENT_LEADING,
                           DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

        if (focused_) {
            float textWidth, textHeight;
            std::wstring beforeCursor = text_.substr(0, cursorPos_);
            renderer->measureText(beforeCursor, font.get(), textWidth, textHeight);

            float cursorX = textRect.x + textWidth;
            float cursorY1 = bounds_.y + 5;
            float cursorY2 = bounds_.y + bounds_.height - 5;

            auto cursorBrush = renderer->createSolidBrush(Color::fromRGB(0, 0, 0));
            renderer->drawLine(Point(cursorX, cursorY1), Point(cursorX, cursorY2),
                               cursorBrush.get(), 1);
        }
    }
}

void TextBox::onMouseDown(const MouseEvent& e) {
    focused_ = true;
}

void TextBox::onKeyDown(const KeyEvent& e) {
    if (readOnly_) return;

    if (e.key == KeyCode::Backspace && cursorPos_ > 0) {
        text_.erase(cursorPos_ - 1, 1);
        cursorPos_--;
        if (onTextChangedCallback_) {
            onTextChangedCallback_(text_);
        }
    } else if (e.key == KeyCode::Delete && cursorPos_ < static_cast<int>(text_.length())) {
        text_.erase(cursorPos_, 1);
        if (onTextChangedCallback_) {
            onTextChangedCallback_(text_);
        }
    } else if (e.key == KeyCode::Left && cursorPos_ > 0) {
        cursorPos_--;
    } else if (e.key == KeyCode::Right && cursorPos_ < static_cast<int>(text_.length())) {
        cursorPos_++;
    } else if (e.key == KeyCode::Home) {
        cursorPos_ = 0;
    } else if (e.key == KeyCode::End) {
        cursorPos_ = text_.length();
    }
}

void TextBox::onChar(wchar_t c) {
    if (readOnly_) return;

    if (c >= 32 && c != 127) {
        text_.insert(cursorPos_, 1, c);
        cursorPos_++;
        if (onTextChangedCallback_) {
            onTextChangedCallback_(text_);
        }
    }
}

// CheckBox implementation
CheckBox::CheckBox(const std::wstring& text)
    : text_(text)
    , checked_(false) {
    setSize(20, 20);
}

void CheckBox::setChecked(bool checked) {
    if (checked_ != checked) {
        checked_ = checked;
        if (onChangedCallback_) {
            onChangedCallback_(checked_);
        }
    }
}

void CheckBox::draw(Renderer* renderer) {
    if (!visible_) return;

    Rect boxRect(bounds_.x, bounds_.y, 20, 20);

    auto bgBrush = renderer->createSolidBrush(Color::fromRGB(255, 255, 255));
    renderer->fillRectangle(boxRect, bgBrush.get());

    Color borderCol = hovered_ ? Color::fromRGB(70, 130, 180) : Color::fromRGB(128, 128, 128);
    auto borderBrush = renderer->createSolidBrush(borderCol);
    renderer->drawRectangle(boxRect, borderBrush.get(), 1);

    if (checked_) {
        auto checkBrush = renderer->createSolidBrush(Color::fromRGB(70, 130, 180));
        Rect checkRect(bounds_.x + 4, bounds_.y + 4, 12, 12);
        renderer->fillRectangle(checkRect, checkBrush.get());
    }

    if (!text_.empty()) {
        Rect textRect(bounds_.x + 25, bounds_.y, bounds_.width - 25, 20);
        auto font = renderer->createFont(L"Segoe UI", 14);
        auto textBrush = renderer->createSolidBrush(Color::fromRGB(0, 0, 0));
        renderer->drawText(text_, textRect, font.get(), textBrush.get(),
                           DWRITE_TEXT_ALIGNMENT_LEADING,
                           DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
}

void CheckBox::onMouseDown(const MouseEvent& e) {
    if (enabled_ && e.button == MouseButton::Left) {
        setChecked(!checked_);
    }
}

// Slider implementation
Slider::Slider(float min, float max, float value)
    : min_(min)
    , max_(max)
    , value_(std::clamp(value, min, max))
    , dragging_(false) {
    setSize(200, 20);
}

void Slider::setValue(float value) {
    float newValue = std::clamp(value, min_, max_);
    if (value_ != newValue) {
        value_ = newValue;
        if (onValueChangedCallback_) {
            onValueChangedCallback_(value_);
        }
    }
}

void Slider::setRange(float min, float max) {
    min_ = min;
    max_ = max;
    setValue(value_);
}

void Slider::draw(Renderer* renderer) {
    if (!visible_) return;

    float trackHeight = 4;
    float trackY = bounds_.y + (bounds_.height - trackHeight) / 2;
    Rect trackRect(bounds_.x, trackY, bounds_.width, trackHeight);

    auto trackBrush = renderer->createSolidBrush(Color::fromRGB(200, 200, 200));
    renderer->fillRoundedRectangle(trackRect, 2, 2, trackBrush.get());

    float ratio = (value_ - min_) / (max_ - min_);
    Rect fillRect(bounds_.x, trackY, bounds_.width * ratio, trackHeight);
    auto fillBrush = renderer->createSolidBrush(Color::fromRGB(70, 130, 180));
    renderer->fillRoundedRectangle(fillRect, 2, 2, fillBrush.get());

    float thumbRadius = 8;
    float thumbX = bounds_.x + bounds_.width * ratio;
    float thumbY = bounds_.y + bounds_.height / 2;

    Color thumbColor = dragging_ ? Color::fromRGB(65, 105, 225) :
                       hovered_ ? Color::fromRGB(100, 149, 237) :
                       Color::fromRGB(70, 130, 180);
    auto thumbBrush = renderer->createSolidBrush(thumbColor);
    renderer->fillCircle(Point(thumbX, thumbY), thumbRadius, thumbBrush.get());

    auto borderBrush = renderer->createSolidBrush(Color::fromRGB(50, 50, 50));
    renderer->drawCircle(Point(thumbX, thumbY), thumbRadius, borderBrush.get(), 1);
}

void Slider::onMouseDown(const MouseEvent& e) {
    if (enabled_ && e.button == MouseButton::Left) {
        dragging_ = true;
        float ratio = std::clamp((e.x - bounds_.x) / bounds_.width, 0.0f, 1.0f);
        setValue(min_ + ratio * (max_ - min_));
    }
}

void Slider::onMouseMove(const MouseEvent& e) {
    if (dragging_) {
        float ratio = std::clamp((e.x - bounds_.x) / bounds_.width, 0.0f, 1.0f);
        setValue(min_ + ratio * (max_ - min_));
    }
}

void Slider::onMouseUp(const MouseEvent& e) {
    if (e.button == MouseButton::Left) {
        dragging_ = false;
    }
}

// Panel implementation
Panel::Panel()
    : bgColor_(Color::fromRGB(240, 240, 240))
    , borderColor_(Color::fromRGB(128, 128, 128))
    , borderWidth_(1) {
}

void Panel::draw(Renderer* renderer) {
    if (!visible_) return;

    auto bgBrush = renderer->createSolidBrush(bgColor_);
    renderer->fillRectangle(bounds_, bgBrush.get());

    if (borderWidth_ > 0) {
        auto borderBrush = renderer->createSolidBrush(borderColor_);
        renderer->drawRectangle(bounds_, borderBrush.get(), borderWidth_);
    }

    for (auto child : children_) {
        if (child->isVisible()) {
            child->draw(renderer);
        }
    }
}

}}
