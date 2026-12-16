#ifndef SCREEN1VIEW_HPP
#define SCREEN1VIEW_HPP

#include <gui_generated/screen1_screen/Screen1ViewBase.hpp>
#include <gui/screen1_screen/Screen1Presenter.hpp>
#include <touchgfx/widgets/canvas/Circle.hpp>
#include <touchgfx/widgets/canvas/PainterRGB565.hpp>

class Screen1View : public Screen1ViewBase
{
public:
    Screen1View();
    virtual ~Screen1View() {}
    virtual void setupScreen();
    virtual void tearDownScreen();
    virtual void handleClickEvent(const ClickEvent& evt);

    void showPcStats(uint8_t cpu, uint8_t ram, uint8_t hh, uint8_t mm, uint8_t ss);
    void showLinkStatus(bool alive);
    void showLeds(uint8_t mask);
    void showControls(uint16_t hue, uint8_t zoom, uint8_t mode, bool rainbow);
    void showInputs(uint8_t present);

protected:
    /* One on-screen dial: a dark 270 degree track with a coloured arc on top. */
    struct Dial
    {
        touchgfx::Circle track;
        touchgfx::Circle arc;
        touchgfx::PainterRGB565 trackPainter;
        touchgfx::PainterRGB565 arcPainter;
    };

    void setupDial(Dial& d, int16_t centerX, int16_t centerY);
    void setDial(Dial& d, uint16_t permille, touchgfx::colortype color);

    touchgfx::Box* tile(uint8_t index);
    touchgfx::TextAreaWithOneWildcard* ledState(uint8_t index);
    touchgfx::Unicode::UnicodeChar* ledStateBuffer(uint8_t index);

    Dial dialA;
    Dial dialB;
    uint8_t ledMask;
    uint8_t modeIndex;
};

#endif // SCREEN1VIEW_HPP
