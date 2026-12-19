#include <gui/screen1_screen/Screen1View.hpp>
#include <touchgfx/Color.hpp>
#include <touchgfx/Unicode.hpp>
#include <touchgfx/canvas_widget_renderer/CanvasWidgetRenderer.hpp>
#include <texts/TextKeysAndLanguages.hpp>

#include "machine_link.h"
#include "input_link.h"

namespace
{
const int16_t DIAL_RADIUS = 38;
const int16_t DIAL_LINE = 7;
const int16_t DIAL_HALF = 135;     /* the track runs from -135 to +135 degrees, 0 = up */
const int16_t DIAL_A_X = 78;
const int16_t DIAL_B_X = 402;
const int16_t DIAL_Y = 206;

/* The dials need more canvas memory than the designer's default. */
uint8_t bigCanvasBuffer[12000];

/* Touch buttons, left to right. */
const uint8_t BUTTON_ACTION[Screen1View::BUTTON_COUNT] = {
    Model::ACT_FAST_REV, Model::ACT_STEP_REV, Model::ACT_PLAY_REV_PAUSE,
    Model::ACT_PLAY_PAUSE, Model::ACT_STEP_FWD, Model::ACT_FAST_FWD
};
const char* const BUTTON_TEXT[Screen1View::BUTTON_COUNT] = { "<<", "<|", "<", ">", "|>", ">>" };
const uint8_t STEP_REV_BUTTON = 1;
const uint8_t STEP_FWD_BUTTON = 4;
const uint8_t NO_BUTTON = 0xFF;
const uint8_t COUNTER_HOLD_TICKS = 60;   /* about one second at 60 frames a second */

/* Machine status lamps: TELEMETRY flag bit i lights lamp i. */
const char* const LAMP_TEXT[Screen1View::LAMP_COUNT] = { "MOTOR", "PREVIEW", "TENSION", "LIMIT" };

touchgfx::colortype rgb(uint8_t r, uint8_t g, uint8_t b)
{
    return touchgfx::Color::getColorFromRGB(r, g, b);
}

touchgfx::colortype stateColor(uint8_t t)
{
    switch (t)
    {
    case TRANSPORT_STOP:
        return rgb(220, 70, 70);
    case TRANSPORT_PAUSE:
        return rgb(240, 180, 40);
    case TRANSPORT_PLAY:
        return rgb(60, 200, 100);
    default:
        return rgb(60, 140, 255);   /* reverse and fast */
    }
}

const char* stateName(uint8_t t)
{
    switch (t)
    {
    case TRANSPORT_STOP:     return "STOP";
    case TRANSPORT_PAUSE:    return "PAUSE";
    case TRANSPORT_PLAY:     return "PLAY >";
    case TRANSPORT_PLAY_REV: return "< PLAY REVERSE";
    case TRANSPORT_FAST_FWD: return "FAST FORWARD >>";
    case TRANSPORT_FAST_REV: return "<< FAST REVERSE";
    default:                 return "?";
    }
}

void setText(touchgfx::Unicode::UnicodeChar* buf, uint16_t size, const char* s)
{
    touchgfx::Unicode::strncpy(buf, s, size);
    buf[size - 1] = 0;
}
}

Screen1View::Screen1View()
    : tensionWanted(false), lampWanted(false), blocked(0), machineFlags(0),
      transport(TRANSPORT_STOP), stoppedFrom(TRANSPORT_STOP), machineTransport(0xFF), lastStep(0), linkAlive(false),
      flashButton(NO_BUTTON), flashTicks(0), counterHold(0)
{
}

void Screen1View::setupScreen()
{
    Screen1ViewBase::setupScreen();
    touchgfx::CanvasWidgetRenderer::setupBuffer(bigCanvasBuffer, sizeof(bigCanvasBuffer));

    buttons[0] = &button0;
    buttons[1] = &button1;
    buttons[2] = &button2;
    buttons[3] = &button3;
    buttons[4] = &button4;
    buttons[5] = &button5;
    buttonLabels[0] = &buttonLabel0;
    buttonLabels[1] = &buttonLabel1;
    buttonLabels[2] = &buttonLabel2;
    buttonLabels[3] = &buttonLabel3;
    buttonLabels[4] = &buttonLabel4;
    buttonLabels[5] = &buttonLabel5;
    buttonBuffers[0] = buttonLabel0Buffer;
    buttonBuffers[1] = buttonLabel1Buffer;
    buttonBuffers[2] = buttonLabel2Buffer;
    buttonBuffers[3] = buttonLabel3Buffer;
    buttonBuffers[4] = buttonLabel4Buffer;
    buttonBuffers[5] = buttonLabel5Buffer;
    /* six transport buttons across the bottom; the designer's seventh is not used */
    button6.setVisible(false);
    buttonLabel6.setVisible(false);
    for (uint8_t i = 0; i < BUTTON_COUNT; i++)
    {
        int16_t x = (int16_t)(6 + i * 79);
        buttons[i]->setPosition(x, 266, 73, 50);
        buttonLabels[i]->setPosition(x, 278, 73, 26);
        setText(buttonBuffers[i], BUTTONLABEL0_SIZE, BUTTON_TEXT[i]);
    }

    setText(frameTextBuffer, FRAMETEXT_SIZE, "-------");
    setText(infoTextBuffer, INFOTEXT_SIZE, "WAITING FOR THE MACHINE");
    setText(statusTextBuffer, STATUSTEXT_SIZE, "NO MACHINE");
    setText(inputTextBuffer, INPUTTEXT_SIZE, "LOOKING FOR KEYS");

    /* machine status lamps: two rows of two, each with its name inside */
    for (uint8_t i = 0; i < LAMP_COUNT; i++)
    {
        int16_t x = 144 + (i % 2) * 98;
        int16_t y = 178 + (i / 2) * 30;
        lamps[i].setPosition(x, y, 94, 26);
        lamps[i].setColor(rgb(40, 48, 66));
        add(lamps[i]);
        setText(lampBuffers[i], 10, LAMP_TEXT[i]);
        lampLabels[i].setTypedText(touchgfx::TypedText(T___SINGLEUSE_INPT));
        lampLabels[i].setWildcard(lampBuffers[i]);
        lampLabels[i].setPosition(x, y + 1, 94, 26);
        lampLabels[i].setColor(rgb(120, 128, 144));
        add(lampLabels[i]);
    }

    /* The frame counter sits on the right (its text is right-aligned), with the
     * fps and timecode line under it. The run speed button takes the left. */
    frameText.setPosition(150, 28, 322, 68);
    infoText.setPosition(150, 96, 322, 26);
    statusText.setPosition(180, 4, 268, 26);
    linkLight.setPosition(454, 8, 18, 18);
    linkLight.setColor(rgb(220, 50, 50));
    add(linkLight);
    fpsBox.setPosition(8, 32, 130, 86);
    fpsBox.setColor(rgb(40, 48, 66));
    add(fpsBox);
    fpsNumber.setTypedText(touchgfx::TypedText(T___SINGLEUSE_FRAM));
    fpsNumber.setWildcard(fpsNumberBuffer);
    fpsNumber.setColor(rgb(255, 255, 255));
    fpsNumber.setPosition(8, 26, 110, 68);
    add(fpsNumber);
    setText(fpsLabelBuffer, 10, "FPS SET");
    fpsLabel.setTypedText(touchgfx::TypedText(T___SINGLEUSE_INPT));
    fpsLabel.setWildcard(fpsLabelBuffer);
    fpsLabel.setColor(rgb(150, 160, 180));
    fpsLabel.setPosition(8, 90, 130, 26);
    add(fpsLabel);

    /* TENSION above the framing dial, preview LAMP above the exposure dial.
     * Both are screen buttons: touch toggles them. */
    setupScreenButton(tensionBox, tensionText, tensionBuffer, 8);
    setupScreenButton(lampBox, lampText, lampBuffer, 342);
    paintTension();
    paintLamp();

    /* make room for those buttons: narrower state line, smaller dials lower down */
    stateText.setPosition(140, 124, 200, 26);
    dialValueA.setPosition(DIAL_A_X - 60, DIAL_Y - 18, 120, 26);
    dialValueB.setPosition(DIAL_B_X - 60, DIAL_Y - 18, 120, 26);
    dialLabelA.setPosition(DIAL_A_X - 60, DIAL_Y + 8, 120, 14);
    dialLabelB.setPosition(DIAL_B_X - 60, DIAL_Y + 8, 120, 14);
    setupDial(dialA, DIAL_A_X, DIAL_Y);
    setupDial(dialB, DIAL_B_X, DIAL_Y);
    /* the value texts sit inside the dials, so draw them on top */
    remove(dialValueA);
    remove(dialValueB);
    add(dialValueA);
    add(dialValueB);
    remove(dialLabelA);
    remove(dialLabelB);
    add(dialLabelA);
    add(dialLabelB);
}

void Screen1View::tearDownScreen()
{
    Screen1ViewBase::tearDownScreen();
}

void Screen1View::setupDial(Dial& d, int16_t centerX, int16_t centerY)
{
    const int16_t size = 2 * (DIAL_RADIUS + DIAL_LINE);
    const int16_t c = size / 2;

    d.track.setPosition(centerX - c, centerY - c, size, size);
    d.track.setCenter(c, c);
    d.track.setRadius(DIAL_RADIUS);
    d.track.setLineWidth(DIAL_LINE);
    d.track.setArc(-DIAL_HALF, DIAL_HALF);
    d.track.setCapPrecision(10);
    d.trackPainter.setColor(rgb(44, 54, 80));
    d.track.setPainter(d.trackPainter);
    add(d.track);

    d.arc.setPosition(centerX - c, centerY - c, size, size);
    d.arc.setCenter(c, c);
    d.arc.setRadius(DIAL_RADIUS);
    d.arc.setLineWidth(DIAL_LINE);
    d.arc.setArc(-1, 1);
    d.arc.setCapPrecision(10);
    d.arcPainter.setColor(rgb(255, 255, 255));
    d.arc.setPainter(d.arcPainter);
    add(d.arc);
}

void Screen1View::setDialArc(Dial& d, int16_t from, int16_t to, touchgfx::colortype color)
{
    if (to - from < 2)
    {
        to = from + 2;   /* keep a dot visible */
    }
    d.arc.invalidate();
    d.arc.setArc(from, to);
    d.arcPainter.setColor(color);
    d.arc.invalidate();
}

void Screen1View::handleClickEvent(const ClickEvent& evt)
{
    Screen1ViewBase::handleClickEvent(evt);
    if (evt.getType() != ClickEvent::PRESSED)
    {
        if (counterHold)
        {
            /* let go before the second was up: no reset */
            counterHold = 0;
            frameText.setColor(rgb(255, 255, 255));
            frameText.invalidate();
        }
        return;
    }
    if (frameText.getRect().intersect(evt.getX(), evt.getY()))
    {
        /* hold the counter for a second to zero it */
        counterHold = 1;
        frameText.setColor(rgb(240, 170, 30));
        frameText.invalidate();
        return;
    }
    if (tensionBox.getRect().intersect(evt.getX(), evt.getY()))
    {
        presenter->buttonPressed(Model::ACT_TENSION);
        return;
    }
    if (fpsBox.getRect().intersect(evt.getX(), evt.getY()))
    {
        presenter->buttonPressed(Model::ACT_FPS);
        return;
    }
    if (lampBox.getRect().intersect(evt.getX(), evt.getY()))
    {
        presenter->buttonPressed(Model::ACT_LAMP);
        return;
    }
    for (uint8_t i = 0; i < BUTTON_COUNT; i++)
    {
        if (buttons[i]->getRect().intersect(evt.getX(), evt.getY()))
        {
            presenter->buttonPressed(BUTTON_ACTION[i]);
            return;
        }
    }
}

void Screen1View::handleTickEvent()
{
    if (counterHold && ++counterHold > COUNTER_HOLD_TICKS)
    {
        counterHold = 0;
        frameText.setColor(rgb(255, 255, 255));
        frameText.invalidate();
        presenter->buttonPressed(Model::ACT_COUNTER_RESET);
    }
    if (flashTicks && --flashTicks == 0)
    {
        flashButton = NO_BUTTON;
        paintButtons();
    }
}

void Screen1View::showFpsSet(uint8_t fps)
{
    fpsNumber.invalidate();
    Unicode::snprintf(fpsNumberBuffer, 4, "%d", fps);
    /* the number font is right-aligned: size the box to the digits and centre it */
    fpsNumber.resizeToCurrentText();
    fpsNumber.setX((int16_t)(8 + (130 - fpsNumber.getWidth()) / 2));
    fpsNumber.invalidate();
}

void Screen1View::showTransport(uint8_t t, int8_t step, uint8_t stopped)
{
    transport = t;
    stoppedFrom = stopped;
    lastStep = step;
    if (step)
    {
        flashButton = step > 0 ? STEP_FWD_BUTTON : STEP_REV_BUTTON;
        flashTicks = 12;   /* about 0.2 s */
    }
    blocked = 0;
    paintButtons();
    showState();
}

void Screen1View::paintButtons()
{
    /* white at rest, green while running, red once stopped; steps flash green */
    for (uint8_t i = 0; i < BUTTON_COUNT; i++)
    {
        uint8_t look = Model::lookFor(BUTTON_ACTION[i], transport, stoppedFrom);
        if (i == flashButton)
        {
            look = Model::LOOK_RUN;
        }
        touchgfx::colortype c = rgb(235, 235, 235);
        touchgfx::colortype tc = rgb(20, 24, 32);
        if (look == Model::LOOK_RUN)
        {
            c = rgb(40, 190, 80);
            tc = rgb(255, 255, 255);
        }
        else if (look == Model::LOOK_STOPPED)
        {
            c = rgb(220, 50, 50);
            tc = rgb(255, 255, 255);
        }
        buttons[i]->setColor(c);
        buttons[i]->invalidate();
        buttonLabels[i]->setColor(tc);
        buttonLabels[i]->invalidate();
    }
}

void Screen1View::showState()
{
    if (blocked)
    {
        setText(stateTextBuffer, STATETEXT_SIZE, blocked == Model::BLOCK_NO_TENSION ? "NO TENSION"
                                                : blocked == Model::BLOCK_NO_LINK ? "LINK LOST"
                                                : "PREVIEW LAMP ON");
        stateText.setColor(rgb(240, 170, 30));
        stateText.invalidate();
        return;
    }
    if (lastStep)
    {
        Unicode::snprintf(stateTextBuffer, STATETEXT_SIZE, lastStep > 0 ? "STEP +%d" : "STEP %d", lastStep);
    }
    else
    {
        setText(stateTextBuffer, STATETEXT_SIZE, stateName(transport));
    }
    /* full colour once the machine reports the same state, grey until then */
    bool confirmed = linkAlive && machineTransport == transport;
    stateText.setColor(confirmed || lastStep ? stateColor(transport) : rgb(120, 128, 144));
    stateText.invalidate();
}

void Screen1View::showControls(int16_t framing, uint16_t exposure)
{
    /* Dial A: framing, centred at the top, up to the right, down to the left */
    int16_t angle = (int16_t)((int32_t)framing * DIAL_HALF / Model::FRAMING_LIMIT);
    touchgfx::colortype cyan = rgb(40, 210, 230);
    if (angle >= 0)
    {
        setDialArc(dialA, -1, angle + 1, cyan);
    }
    else
    {
        setDialArc(dialA, angle - 1, 1, cyan);
    }
    if (framing > 0)
    {
        Unicode::snprintf(dialValueABuffer, DIALVALUEA_SIZE, "+%d", framing);
    }
    else
    {
        Unicode::snprintf(dialValueABuffer, DIALVALUEA_SIZE, "%d", framing);
    }
    dialValueA.invalidate();

    /* Dial B: exposure, 0 at the left end to 100 % at the right end */
    int16_t end = (int16_t)(-DIAL_HALF + (int32_t)2 * DIAL_HALF * exposure / Model::EXPOSURE_MAX);
    uint8_t warm = (uint8_t)(90 + 165u * exposure / Model::EXPOSURE_MAX);
    setDialArc(dialB, -DIAL_HALF, end, rgb(warm, (uint8_t)(warm * 3 / 4), 60));
    Unicode::snprintf(dialValueBBuffer, DIALVALUEB_SIZE, "%d.%d", exposure / 10, exposure % 10);
    uint16_t n = Unicode::strlen(dialValueBBuffer);
    if (n + 1 < DIALVALUEB_SIZE)
    {
        dialValueBBuffer[n] = '%';
        dialValueBBuffer[n + 1] = 0;
    }
    dialValueB.invalidate();
}

void Screen1View::showInputs(uint8_t present)
{
    /* boards found on the I2C bus: NeoKeys counted, dials A and B */
    int keyBoards = INPUT_KEY_BOARDS(present);
    int dials = ((present & INPUT_PRESENT_DIAL_A) ? 1 : 0) + ((present & INPUT_PRESENT_DIAL_B) ? 1 : 0);
    Unicode::snprintf(inputTextBuffer, INPUTTEXT_SIZE, "KEYS %d  DIALS %d", keyBoards, dials);
    inputText.setColor(keyBoards > 0 && dials == 2 ? rgb(80, 200, 120) : rgb(240, 180, 40));
    inputText.invalidate();
}

void Screen1View::showMachineLink(bool alive)
{
    linkAlive = alive;
    paintTension();
    paintLamp();
    /* link light: which machine the panel is hearing */
    touchgfx::colortype c;
    if (!alive)
    {
        setText(statusTextBuffer, STATUSTEXT_SIZE, machine_link.rx_frames ? "LINK LOST" : "NO MACHINE");
        c = rgb(220, 50, 50);
    }
    else if (machine_link.source == 1)
    {
        setText(statusTextBuffer, STATUSTEXT_SIZE, "767 LINK OK");
        c = rgb(60, 200, 100);
    }
    else
    {
        setText(statusTextBuffer, STATUSTEXT_SIZE, "PC SIMULATOR");
        c = rgb(240, 170, 30);
    }
    statusText.setColor(c);
    statusText.invalidate();
    linkLight.setColor(c);
    linkLight.invalidate();
    if (!alive)
    {
        setText(infoTextBuffer, INFOTEXT_SIZE, "WAITING FOR THE MACHINE");
        infoText.invalidate();
    }
    showState();
}

void Screen1View::showTelemetry(int32_t frame, uint16_t fpsX100, uint16_t flags, uint8_t mt)
{
    if (machine_link.telemetry_count == 0)
    {
        return;   /* nothing heard yet */
    }
    if (frame >= 0)
    {
        Unicode::snprintf(frameTextBuffer, FRAMETEXT_SIZE, "%07d", (int)frame);
    }
    else
    {
        Unicode::snprintf(frameTextBuffer, FRAMETEXT_SIZE, "-%06d", (int)-frame);
    }
    frameText.invalidate();

    /* timecode from the frame count at the nominal (whole) frame rate */
    int fps = (fpsX100 + 50) / 100;
    if (fps > 0)
    {
        int32_t f = frame < 0 ? -frame : frame;
        int ff = (int)(f % fps);
        int32_t secs = f / fps;
        Unicode::snprintf(infoTextBuffer, INFOTEXT_SIZE,
                          frame < 0 ? "%d.%02d FPS   TC -%02d:%02d:%02d:%02d" : "%d.%02d FPS   TC %02d:%02d:%02d:%02d",
                          fpsX100 / 100, fpsX100 % 100,
                          (int)(secs / 3600), (int)(secs / 60 % 60), (int)(secs % 60), ff);
    }
    else
    {
        setText(infoTextBuffer, INFOTEXT_SIZE, "0.00 FPS");
    }
    infoText.invalidate();

    for (uint8_t i = 0; i < LAMP_COUNT; i++)
    {
        bool on = (flags >> i) & 1u;
        lamps[i].setColor(on ? rgb(255, 176, 32) : rgb(40, 48, 66));
        lamps[i].invalidate();
        lampLabels[i].setColor(on ? rgb(20, 20, 20) : rgb(120, 128, 144));
        lampLabels[i].invalidate();
    }
    if (flags != machineFlags)
    {
        machineFlags = flags;
        paintTension();
        paintLamp();
    }

    if (mt != machineTransport)
    {
        machineTransport = mt;
        showState();
    }
}

void Screen1View::showTension(bool on)
{
    tensionWanted = on;
    blocked = 0;
    paintTension();
    showState();
}

/* Off: grey. Asked for: amber until the machine reports the film is taut,
 * then green. */
void Screen1View::paintTension()
{
    bool confirmed = linkAlive && (machineFlags & ML_FLAG_TENSION);
    if (!tensionWanted)
    {
        setText(tensionBuffer, 16, "NO TENSION");
        tensionBox.setColor(rgb(40, 48, 66));
        tensionText.setColor(rgb(170, 178, 196));
    }
    else if (confirmed)
    {
        setText(tensionBuffer, 16, "TENSION ON");
        tensionBox.setColor(rgb(40, 170, 90));
        tensionText.setColor(rgb(255, 255, 255));
    }
    else
    {
        setText(tensionBuffer, 16, "TENSIONING");
        tensionBox.setColor(rgb(240, 170, 30));
        tensionText.setColor(rgb(20, 20, 20));
    }
    tensionBox.invalidate();
    tensionText.invalidate();
}
void Screen1View::setupScreenButton(touchgfx::Box& box, touchgfx::TextAreaWithOneWildcard& text,
                                    touchgfx::Unicode::UnicodeChar* buffer, int16_t x)
{
    box.setPosition(x, 124, 130, 30);
    add(box);
    text.setTypedText(touchgfx::TypedText(T___SINGLEUSE_INPT));
    text.setWildcard(buffer);
    text.setPosition(x, 127, 130, 26);
    add(text);
}

void Screen1View::showLamp(bool on)
{
    lampWanted = on;
    blocked = 0;
    paintLamp();
    showState();
}

/* The preview lamp: grey when off, soft yellow when on (amber until the machine reports it). */
void Screen1View::paintLamp()
{
    bool confirmed = linkAlive && (machineFlags & ML_FLAG_LAMP);
    setText(lampBuffer, 16, lampWanted ? "LAMP ON" : "LAMP OFF");
    if (!lampWanted)
    {
        lampBox.setColor(rgb(40, 48, 66));
        lampText.setColor(rgb(170, 178, 196));
    }
    else
    {
        lampBox.setColor(confirmed ? rgb(250, 220, 110) : rgb(240, 170, 30));
        lampText.setColor(rgb(20, 20, 20));
    }
    lampBox.invalidate();
    lampText.invalidate();
}

/* A transport key was pressed while the film may not move: say why. */
void Screen1View::showBlocked(uint8_t reason)
{
    blocked = reason;
    showState();
}