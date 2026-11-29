#pragma once

#include "DigitCore.h"

#include <Bitmap.h>
#include <View.h>

class DrawingView : public BView {
public:
    explicit DrawingView(uint32 changedMessage = 0);

    void Draw(BRect update) override;
    void MouseDown(BPoint point) override;
    void MouseMoved(BPoint point, uint32 transit, const BMessage* drag) override;
    void MouseUp(BPoint point) override;

    void Clear();
    bool HasInk() const { return fHasInk; }
    std::optional<digits::Pixels> Vectorize() const;

private:
    static constexpr int kSide = 252;
    void StrokeTo(BPoint point);
    void Stamp(int centerX, int centerY);

    std::array<std::uint8_t, kSide * kSide> fInk{};
    BBitmap fBitmap;
    BPoint fLast;
    uint32 fChangedMessage;
    bool fDrawing = false;
    bool fHasInk = false;
};
