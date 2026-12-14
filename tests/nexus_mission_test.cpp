#include "../src/core/nexus_mission.h"
#include "nexus_panel.h"
int main(int argc, char **argv) {
    using namespace Mission;
    Model m;
    Panel panel;
    Scope<Panel> view{panel, m};
    for (int i = 0; i < 1000; i++) {
        float e = (i % 91) * .01f, u = tau * i / 1000.f, a = anomaly(u, e);
        assert(fabsf(a - e * sinf(a) - u) < .00001f);
    }
    Point q;
    assert(project(0, 0, 0, q) && q.x == 83 && q.y == 85);
    assert(!project(0, 179, 0, q));
    m.battery = 74;
    m.heap = 106;
    m.cpu = 240;
    m.lat = 48.86f;
    m.lon = 2.35f;
    strcpy(m.tag, "METEO");
    strcpy(m.date, "2026-12-14T01:00");
    for (int i = 0; i < 160; i++) m.sample(-86 + int(9 * sinf(i * .24f)) + ((i % 24) < 4 ? 26 : 0));
    for (int page = 0; page <= 6; page++) {
        m.mode = View(page);
        for (int f = 0; f < 40; ++f) {
            m.t = f * .1f;
            if (page == Globe && f % 2 == 0) m.adjust(1);
            if (page == Signal) m.sample(-86 + int(9 * sinf(f * .24f)) + ((f % 24) < 4 ? 26 : 0));
            view.draw();
            if (argc == 2) panel.save(argv[1], page, f);
        }
        m.adjust(500);
        view.draw();
        m.adjust(-500);
        view.draw();
    }
    assert(m.samples == 200 && m.peak <= -51);
    puts("7 views, 1000 Kepler solves, projection and RSSI buffer OK");
}
