#include "DrawingView.h"

#include <Message.h>
#include <Window.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

constexpr int kPenRadius = 6;

} // namespace

DrawingView::DrawingView(uint32 changedMessage)
    : BView("canvas", B_WILL_DRAW),
      fBitmap(BRect(0, 0, kSide - 1, kSide - 1), B_RGB32),
      fChangedMessage(changedMessage)
{
    const BSize size(kSide - 1, kSide - 1);
    SetExplicitMinSize(size);
    SetExplicitMaxSize(size);
    SetExplicitPreferredSize(size);
    SetExplicitAlignment(BAlignment(B_ALIGN_HORIZONTAL_CENTER, B_ALIGN_VERTICAL_CENTER));
    Clear();
}

void DrawingView::Draw(BRect update)
{
    if (fBitmap.IsValid())
        DrawBitmap(&fBitmap, update & Bounds(), update & Bounds());

    SetHighColor(ui_color(B_CONTROL_BORDER_COLOR));
    StrokeRect(Bounds());
}

void DrawingView::MouseDown(BPoint point)
{
    int32 buttons = 0;
    const BMessage* message = Window()->CurrentMessage();
    if (message != nullptr && message->FindInt32("buttons", &buttons) == B_OK
        && (buttons & B_PRIMARY_MOUSE_BUTTON) == 0) {
        return;
    }

    SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
    fDrawing = true;
    fLast = point;
    StrokeTo(point);
    if (fChangedMessage != 0)
        Window()->PostMessage(fChangedMessage);
}

void DrawingView::MouseMoved(BPoint point, uint32, const BMessage*)
{
    if (fDrawing)
        StrokeTo(point);
}

void DrawingView::MouseUp(BPoint point)
{
    if (fDrawing)
        StrokeTo(point);
    fDrawing = false;
}

void DrawingView::Clear()
{
    fDrawing = false;
    fHasInk = false;
    fInk.fill(0);
    if (fBitmap.IsValid())
        std::memset(fBitmap.Bits(), 255, fBitmap.BitsLength());
    Invalidate();
}

std::optional<digits::Pixels> DrawingView::Vectorize() const
{
    return digits::Normalize(fInk.data(), kSide, kSide);
}

void DrawingView::StrokeTo(BPoint point)
{
    point.x = std::clamp(point.x, 0.0f, float(kSide - 1));
    point.y = std::clamp(point.y, 0.0f, float(kSide - 1));
    const float dx = point.x - fLast.x;
    const float dy = point.y - fLast.y;
    const int steps = std::max(1, int(std::ceil(std::max(std::abs(dx), std::abs(dy)))));
    for (int step = 0; step <= steps; ++step) {
        const float t = float(step) / steps;
        Stamp(int(std::lround(fLast.x + dx * t)), int(std::lround(fLast.y + dy * t)));
    }

    Invalidate(BRect(std::min(fLast.x, point.x) - kPenRadius - 1,
        std::min(fLast.y, point.y) - kPenRadius - 1,
        std::max(fLast.x, point.x) + kPenRadius + 1,
        std::max(fLast.y, point.y) + kPenRadius + 1) & Bounds());
    fLast = point;
}

void DrawingView::Stamp(int centerX, int centerY)
{
    auto* bits = fBitmap.IsValid() ? static_cast<std::uint8_t*>(fBitmap.Bits()) : nullptr;
    for (int y = std::max(0, centerY - kPenRadius);
         y <= std::min(kSide - 1, centerY + kPenRadius); ++y) {
        for (int x = std::max(0, centerX - kPenRadius);
             x <= std::min(kSide - 1, centerX + kPenRadius); ++x) {
            const int dx = x - centerX;
            const int dy = y - centerY;
            if (dx * dx + dy * dy <= kPenRadius * kPenRadius) {
                fHasInk = true;
                fInk[y * kSide + x] = 255;
                if (bits != nullptr) {
                    auto* pixel = bits + y * fBitmap.BytesPerRow() + x * 4;
                    pixel[0] = pixel[1] = pixel[2] = 0;
                }
            }
        }
    }
}
