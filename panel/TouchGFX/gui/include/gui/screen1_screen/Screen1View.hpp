#ifndef SCREEN1VIEW_HPP
#define SCREEN1VIEW_HPP

#include <gui_generated/screen1_screen/Screen1ViewBase.hpp>
#include <gui/screen1_screen/Screen1Presenter.hpp>
#include <touchgfx/widgets/Box.hpp>
#include <touchgfx/widgets/canvas/Circle.hpp>
#include <touchgfx/widgets/canvas/PainterRGB565.hpp>

class Screen1View : public Screen1ViewBase
{
public:
    static const uint8_t BUTTON_COUNT = 6;
    static const uint8_t LAMP_COUNT = 4;

    Screen1View();
    virtual ~Screen1View() {}
    virtual void setupScreen();
    virtual void tearDownScreen();
    virtual void handleClickEvent(const ClickEvent& evt);
    virtual void handleTickEvent();

    void showTransport(uint8_t transport, int8_t step, uint8_t stoppedFrom);
    void showControls(int16_t framing, uint16_t exposure);
    void showInputs(uint8_t present);
    void showMachineLink(bool alive);
    void showTension(bool on);
    void showLamp(bool on);
    void showFpsSet(uint8_t fps);
    void showBlocked(uint8_t reason);
    void showTelemetry(int32_t frame, uint16_t fpsX100, uint16_t flags, uint8_t machineTransport);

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
    void setDialArc(Dial& d, int16_t from, int16_t to, touchgfx::colortype color);
    void showState();
    void paintButtons();
    void paintTension();
    void paintLamp();
    void setupScreenButton(touchgfx::Box& box, touchgfx::TextAreaWithOneWildcard& text,
                           touchgfx::Unicode::UnicodeChar* buffer, int16_t x);

    Dial dialA;
    Dial dialB;
    touchgfx::Box lamps[LAMP_COUNT];
    touchgfx::TextAreaWithOneWildcard lampLabels[LAMP_COUNT];
    touchgfx::Unicode::UnicodeChar lampBuffers[LAMP_COUNT][10];
    touchgfx::Box tensionBox;
    touchgfx::TextAreaWithOneWildcard tensionText;
    touchgfx::Unicode::UnicodeChar tensionBuffer[16];
    /* run speed button, left of the frame counter: touch steps 6/12/16/18/24 */
    touchgfx::Box linkLight;   /* top right: green 767, amber PC stand-in, red lost */
    touchgfx::Box fpsBox;
    touchgfx::TextAreaWithOneWildcard fpsNumber;
    touchgfx::Unicode::UnicodeChar fpsNumberBuffer[4];
    touchgfx::TextAreaWithOneWildcard fpsLabel;
    touchgfx::Unicode::UnicodeChar fpsLabelBuffer[10];
    touchgfx::Box lampBox;
    touchgfx::TextAreaWithOneWildcard lampText;
    touchgfx::Unicode::UnicodeChar lampBuffer[16];
    bool tensionWanted;
    bool lampWanted;
    uint8_t blocked;
    uint16_t machineFlags;
    touchgfx::Box* buttons[BUTTON_COUNT];
    touchgfx::TextAreaWithOneWildcard* buttonLabels[BUTTON_COUNT];
    touchgfx::Unicode::UnicodeChar* buttonBuffers[BUTTON_COUNT];

    uint8_t transport;
    uint8_t stoppedFrom;
    uint8_t machineTransport;
    int8_t lastStep;
    bool linkAlive;
    uint8_t flashButton;    /* a step button lights up for a moment */
    uint8_t flashTicks;
    uint8_t counterHold;    /* ticks the frame counter has been held down (0 = not) */
};

#endif // SCREEN1VIEW_HPP
