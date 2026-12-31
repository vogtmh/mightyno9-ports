#include "../src/port/render_size.h"
#include "../src/input_bindings.h"
#include <assert.h>
#include <math.h>

int main(void) {
    assert(port_quality_parse((const unsigned char *)"MN9HQ001", 8));
    assert(!port_quality_parse((const unsigned char *)"MN9HQ002", 8));
    assert(!port_quality_parse((const unsigned char *)"MN9HQ001\n", 9));
    assert(!port_quality_parse((const unsigned char *)"MN9HQ00", 7));
    assert(port_scaled_extent(960, 1920, 960) == 1920);
    assert(port_scaled_extent(544, 1080, 544) == 1080);
    assert(port_scaled_extent(480, 1920, 960) == 960);
    assert(port_scaled_extent(272, 1080, 544) == 540);
    int resolution = -1;
    assert(port_desktop_resolution_parse("1080p", &resolution) && resolution == 1080);
    assert(port_desktop_resolution_parse("native", &resolution) && resolution == 0);
    assert(!port_desktop_resolution_parse(NULL, &resolution) && resolution == 0);
    assert(!port_desktop_resolution_parse("480p", &resolution) && resolution == 0);
    assert(!port_desktop_resolution_valid(480) && !port_desktop_resolution_valid(-1));
    for (int i = 0; i < PORT_DESKTOP_PRESET_COUNT; ++i) {
        assert(port_desktop_resolution_valid(PORT_DESKTOP_PRESETS[i].height));
        assert(port_desktop_resolution_parse(PORT_DESKTOP_PRESETS[i].name, &resolution));
        assert(resolution == PORT_DESKTOP_PRESETS[i].height);
    }

    const PortRenderSize deck = {1280, 800}, desktop = {3440, 1440}, odd = {2305, 1297};
    PortRenderSize actual = port_desktop_resolution_size(deck, 1440);
    assert(actual.w == 1280 && actual.h == 720);
    actual = port_desktop_resolution_size(desktop, 1440);
    assert(actual.w == 2560 && actual.h == 1440);
    const int rw = actual.w, rh = actual.h;
    actual = port_desktop_resolution_size(desktop, 720);
    assert(actual.w == 1280 && actual.h == 720);
    actual = port_desktop_resolution_size((PortRenderSize){1080, 1920}, 0);
    assert(actual.w == 1072 && actual.h == 603);
    actual = port_desktop_resolution_size(odd, 0);
    assert(actual.w == 2304 && actual.h == 1296);
    assert(port_desktop_resolution_count(deck) == 3); /* 360p, 540p, display max (720p) */
    assert(port_desktop_resolution_choice(deck, 540, 1) == 0);
    assert(port_desktop_resolution_choice(deck, 1080, -1) == 540);
    assert(port_desktop_resolution_choice(deck, 720, 1) == 360);
    assert(port_desktop_resolution_choice(deck, 360, -1) == 0);
    assert(port_desktop_resolution_count(odd) == 6);
    assert(port_desktop_resolution_choice(odd, 0, -1) == 1080);
    assert(port_desktop_resolution_count((PortRenderSize){320, 240}) == 1);
    assert(port_desktop_resolution_count((PortRenderSize){0, 0}) == 0);
    float x, y, old_x, old_y;
    assert(port_pointer_position(800, 600, 1600, 1200, rw, rh, &x, &y));
    assert(x == 480 && y == 272);
    assert(port_pointer_position(0, 150, 1600, 1200, rw, rh, &x, &y) && x == 0 && y == 0);
    assert(!port_pointer_position(0, 149, 1600, 1200, rw, rh, &x, &y));
    assert(!port_pointer_position(800, 1050, 1600, 1200, rw, rh, &x, &y));
    assert(port_pointer_position(960, 540, 1920, 1080, 1920, 1080, &x, &y));
    assert(x == 480 && y == 272);
    assert(port_pointer_position(240, 0, 2400, 1080, 1920, 1080, &x, &y));
    assert(x == 0 && y == 0);
    assert(!port_pointer_position(239, 540, 2400, 1080, 1920, 1080, &x, &y));
    assert(!port_pointer_position(2160, 540, 2400, 1080, 1920, 1080, &x, &y));
    assert(!port_pointer_position(0, 0, 0, 1080, 1920, 1080, &x, &y));
    for (int w = 960; w <= 2400; w += 480)
        for (int h = 544; h <= 1600; h += 272)
            for (int px = 0; px < w; px += 120)
                for (int py = 0; py < h; py += 136) {
                    const int valid = port_pointer_position(px, py, w, h, 960, 544, &x, &y);
                    assert(valid == input_pointer_normalize(px, py, w, h, &old_x, &old_y));
                    assert(fabsf(x - old_x) < .001f && fabsf(y - old_y) < .001f);
                }
    return 0;
}
