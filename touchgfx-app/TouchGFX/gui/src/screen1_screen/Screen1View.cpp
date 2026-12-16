#include <gui/screen1_screen/Screen1View.hpp>
#include <touchgfx/Color.hpp>
#include <touchgfx/Unicode.hpp>
#include <touchgfx/canvas_widget_renderer/CanvasWidgetRenderer.hpp>

namespace
{
const uint16_t RAM_BAR_WIDTH = 296;
const int16_t DIAL_RADIUS = 52;
const int16_t DIAL_LINE = 10;
const int16_t DIAL_START = -135;   /* degrees, 0 = up, clockwise */
const int16_t DIAL_SWEEP = 270;

/* The dials need more canvas memory than the designer's default. */
uint8_t bigCanvasBuffer[12000];

struct Theme
{
    uint8_t bg[3];
    uint8_t panel[3];
    uint8_t tile[3];
};

/* MODE key cycles these: navy, forest, plum, ember */
const Theme THEMES[4] = {
    { { 16, 24, 48 }, { 24, 36, 68 }, { 40, 52, 84 } },
    { { 8, 30, 22 },  { 16, 48, 36 }, { 30, 72, 54 } },
    { { 34, 12, 40 }, { 54, 22, 62 }, { 80, 40, 90 } },
    { { 40, 18, 8 },  { 64, 32, 16 }, { 96, 54, 30 } },
};

touchgfx::colortype rgb(const uint8_t c[3])
{
    return touchgfx::Color::getColorFromRGB(c[0], c[1], c[2]);
}

touchgfx::colortype onColor(uint8_t index)
{
    switch (index)
    {
    case 0:
        return touchgfx::Color::getColorFromRGB(0, 170, 80);   /* LD1 green */
    case 1:
        return touchgfx::Color::getColorFromRGB(30, 110, 255); /* LD2 blue  */
    default:
        return touchgfx::Color::getColorFromRGB(220, 40, 40);  /* LD3 red   */
    }
}

touchgfx::colortype hueColor(uint16_t hue)
{
    uint32_t c = Model::hueToRgb(hue);
    return touchgfx::Color::getColorFromRGB((uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c);
}
}

Screen1View::Screen1View() : ledMask(0), modeIndex(0)
{
}

void Screen1View::setupScreen()
{
    Screen1ViewBase::setupScreen();
    touchgfx::CanvasWidgetRenderer::setupBuffer(bigCanvasBuffer, sizeof(bigCanvasBuffer));

    Unicode::strncpy(clockTextBuffer, "--:--:--", CLOCKTEXT_SIZE);
    Unicode::strncpy(cpuTextBuffer, "--", CPUTEXT_SIZE);
    Unicode::strncpy(ramTextBuffer, "--", RAMTEXT_SIZE);
    Unicode::strncpy(statusTextBuffer, "WAITING", STATUSTEXT_SIZE);
    Unicode::strncpy(ledHeadingBuffer, "LOOKING FOR KEYS", LEDHEADING_SIZE);
    cpuGraph.clear();

    setupDial(dialA, 84, 300);
    setupDial(dialB, 236, 300);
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
    d.track.setArc(DIAL_START, DIAL_START + DIAL_SWEEP);
    d.track.setCapPrecision(10);
    d.trackPainter.setColor(touchgfx::Color::getColorFromRGB(50, 60, 90));
    d.track.setPainter(d.trackPainter);
    add(d.track);

    d.arc.setPosition(centerX - c, centerY - c, size, size);
    d.arc.setCenter(c, c);
    d.arc.setRadius(DIAL_RADIUS);
    d.arc.setLineWidth(DIAL_LINE);
    d.arc.setArc(DIAL_START, DIAL_START);
    d.arc.setCapPrecision(10);
    d.arcPainter.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
    d.arc.setPainter(d.arcPainter);
    add(d.arc);
}

void Screen1View::setDial(Dial& d, uint16_t permille, touchgfx::colortype color)
{
    if (permille > 1000)
    {
        permille = 1000;
    }
    int16_t end = (int16_t)(DIAL_START + (int32_t)DIAL_SWEEP * permille / 1000);
    if (end == DIAL_START)
    {
        end = DIAL_START + 1;   /* keep a dot visible at zero */
    }
    d.arc.invalidate();
    d.arc.setArc(DIAL_START, end);
    d.arcPainter.setColor(color);
    d.arc.invalidate();
}

void Screen1View::handleClickEvent(const ClickEvent& evt)
{
    Screen1ViewBase::handleClickEvent(evt);
    if (evt.getType() != ClickEvent::PRESSED)
    {
        return;
    }
    for (uint8_t i = 0; i < 4; i++)
    {
        if (tile(i)->getRect().intersect(evt.getX(), evt.getY()))
        {
            presenter->tilePressed(i);
            return;
        }
    }
}

void Screen1View::showPcStats(uint8_t cpu, uint8_t ram, uint8_t hh, uint8_t mm, uint8_t ss)
{
    Unicode::snprintf(clockTextBuffer, CLOCKTEXT_SIZE, "%02d:%02d:%02d", hh, mm, ss);
    clockText.invalidate();
    Unicode::snprintf(cpuTextBuffer, CPUTEXT_SIZE, "%d", cpu);
    cpuText.invalidate();
    cpuGraph.addDataPoint((int)cpu);
    Unicode::snprintf(ramTextBuffer, RAMTEXT_SIZE, "%d", ram);
    ramText.invalidate();
    ramBar.invalidate();
    ramBar.setWidth((int16_t)(RAM_BAR_WIDTH * ram / 100));
    ramBar.invalidate();
}

void Screen1View::showLinkStatus(bool alive)
{
    Unicode::strncpy(statusTextBuffer, alive ? "LIVE" : "NO DATA", STATUSTEXT_SIZE);
    statusText.setColor(alive ? touchgfx::Color::getColorFromRGB(80, 220, 120)
                              : touchgfx::Color::getColorFromRGB(255, 200, 0));
    statusText.invalidate();
}

void Screen1View::showLeds(uint8_t mask)
{
    ledMask = mask;
    const Theme& t = THEMES[modeIndex];
    for (uint8_t i = 0; i < 3; i++)
    {
        bool on = (mask >> i) & 1u;
        tile(i)->setColor(on ? onColor(i) : rgb(t.tile));
        tile(i)->invalidate();
        Unicode::strncpy(ledStateBuffer(i), on ? "ON" : "OFF", LEDSTATEGREEN_SIZE);
        ledState(i)->invalidate();
    }
}

void Screen1View::showControls(uint16_t hue, uint8_t zoom, uint8_t mode, bool rainbow)
{
    touchgfx::colortype accent = hueColor(hue);

    /* Dial A: hue. Its colour runs through the graph, the CPU text and the MODE tile. */
    setDial(dialA, (uint16_t)(hue * 1000u / 359u), accent);
    if (rainbow)
    {
        Unicode::strncpy(dialValueABuffer, "AUTO", DIALVALUEA_SIZE);
    }
    else
    {
        Unicode::snprintf(dialValueABuffer, DIALVALUEA_SIZE, "%d", hue);
    }
    dialValueA.invalidate();
    cpuGraphLine1Painter.setColor(accent);
    cpuText.setColor(accent);
    cpuText.invalidate();

    /* Dial B: zoom of the CPU graph (full scale = zoom %) */
    setDial(dialB, (uint16_t)((zoom - 10) * 1000u / 90u), touchgfx::Color::getColorFromRGB(255, 160, 60));
    Unicode::snprintf(dialValueBBuffer, DIALVALUEB_SIZE, "%d", zoom);
    uint16_t n = Unicode::strlen(dialValueBBuffer);
    if (n + 1 < DIALVALUEB_SIZE)
    {
        dialValueBBuffer[n] = '%';
        dialValueBBuffer[n + 1] = 0;
    }
    dialValueB.invalidate();
    cpuGraph.setGraphRangeY(0, zoom);
    cpuGraphMajorYAxisGrid.setInterval(zoom / 4 > 0 ? zoom / 4 : 1);
    cpuGraph.invalidate();

    /* MODE key: colour theme */
    if (mode >= Model::MODE_COUNT)
    {
        mode = 0;
    }
    if (mode != modeIndex)
    {
        modeIndex = mode;
        const Theme& t = THEMES[mode];
        background.setColor(rgb(t.bg));
        graphBackground.setColor(rgb(t.panel));
        ramBarBackground.setColor(rgb(t.panel));
        background.invalidate();
        showLeds(ledMask);
    }
    ledButtonMode.setColor(touchgfx::Color::getColorFromRGB(
        (uint8_t)(Model::hueToRgb(hue) >> 17), (uint8_t)(Model::hueToRgb(hue) >> 9 & 0x7F), (uint8_t)((Model::hueToRgb(hue) & 0xFF) >> 1)));
    ledButtonMode.invalidate();
    Unicode::snprintf(ledStateModeBuffer, LEDSTATEMODE_SIZE, "%d", mode + 1);
    ledStateMode.invalidate();
}

void Screen1View::showInputs(uint8_t present)
{
    const char* keys = (present & 0x01u) ? "OK" : "--";
    const char* a = (present & 0x02u) ? "OK" : "--";
    const char* b = (present & 0x04u) ? "OK" : "--";
    Unicode::UnicodeChar k[3], ua[3], ub[3];
    Unicode::strncpy(k, keys, 3);
    Unicode::strncpy(ua, a, 3);
    Unicode::strncpy(ub, b, 3);
    Unicode::snprintf(ledHeadingBuffer, LEDHEADING_SIZE, "KEYS %s   DIALS %s %s", k, ua, ub);
    ledHeading.setColor(present == 0x07u ? touchgfx::Color::getColorFromRGB(80, 220, 120)
                                          : touchgfx::Color::getColorFromRGB(170, 180, 200));
    ledHeading.invalidate();
}

touchgfx::Box* Screen1View::tile(uint8_t index)
{
    switch (index)
    {
    case 0:
        return &ledButtonGreen;
    case 1:
        return &ledButtonBlue;
    case 2:
        return &ledButtonRed;
    default:
        return &ledButtonMode;
    }
}

touchgfx::TextAreaWithOneWildcard* Screen1View::ledState(uint8_t index)
{
    return index == 0 ? &ledStateGreen : index == 1 ? &ledStateBlue : &ledStateRed;
}

touchgfx::Unicode::UnicodeChar* Screen1View::ledStateBuffer(uint8_t index)
{
    return index == 0 ? ledStateGreenBuffer : index == 1 ? ledStateBlueBuffer : ledStateRedBuffer;
}
