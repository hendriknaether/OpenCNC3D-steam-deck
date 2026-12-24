/* The Steam Deck profile's rules and the dither's arithmetic. tests/deck/run.sh */
#include <math.h>
#include "deck_mod.h"
static int fails, checks;
#define CHECK(x) do { checks++; if (!(x)) { fails++; printf("FAIL %d %s\n", __LINE__, #x); } } while (0)
static double fr(double x) { return x - floor(x); }
static double ign(double x, double y) { return fr(52.9829189 * fr(x * 0.06711056 + y * 0.00583715)); }
/* one pixel through FX_FS_RESOLVE's dither and the rounding to eight bits */
static double shown(double c, int x, int y)
{
    const double px = x + 0.5, py = y + 0.5;
    if (c >= 1.0 / 255.0) c += (ign(px, py) - ign(py + 31.7, px + 31.7)) / 255.0;
    c = c < 0 ? 0 : c > 1 ? 1 : c;
    return floor(c * 255.0 + 0.5) / 255.0;
}
int main(int argc, char** argv)
{
    int x, y, k;
    double worst = 0;
    if (argc > 1) return deck_running() == atoi(argv[1]) ? 0 : 1;
    CHECK(deck_is_product("Galileo\n")); CHECK(deck_is_product("Jupiter"));
    CHECK(!deck_is_product("")); CHECK(!deck_is_product("MacBookPro18,1"));
    /* the mean of a flat patch comes back as the value it stands for, wherever between two
       steps that value lies; plain rounding is out by up to half a step */
    for (k = 0; k <= 40; k++) {
        const double c = (12.0 + k / 10.0) / 255.0;
        double s = 0;
        for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) s += shown(c, x, y);
        s = fabs(s / 4096.0 - c) * 255.0;
        if (s > worst) worst = s;
    }
    CHECK(worst < 0.05);
    for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) { CHECK(shown(0, x, y) == 0); CHECK(shown(1, x, y) >= 253.9 / 255); }
    printf("DECK|%s|checks=%d|fails=%d|worst dither error %.3f of a step\n", fails ? "FAIL" : "PASS", checks, fails, worst);
    return fails != 0;
}
