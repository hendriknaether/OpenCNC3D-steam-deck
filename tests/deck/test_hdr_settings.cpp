/* The HDR settings: saved, loaded, and stepped through by the menu. tests/deck/run.sh */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "fx_state.h"
extern "C" {
#include "dosopt.h"
}
static int applied;
static void on_apply(void*, const DOPT_Visuals* v) { applied = v->hdr; }
int main(int, char** argv)
{
    int fails = 0;
#define CHECK(x) do { if (!(x)) { fails++; printf("FAIL %d %s\n", __LINE__, #x); } } while (0)
    static FxState a, b; static DOPT_State st;
    fx_defaults(&a); fx_defaults(&b);
    CHECK(a.hdr_look == 1 && a.hdr_white == 203 && a.hdr_peak == 1000);
    a.hdr_look = 3; a.hdr_white = 250; a.hdr_peak = 800;
    CHECK(fx_save(&a, argv[1])); fx_load(&b, argv[1]);
    CHECK(b.hdr_look == 3 && b.hdr_white == 250 && b.hdr_peak == 800);
    dopt_bind_visuals(&st, on_apply);
    dopt_enh_hdr(&st); CHECK(st.vis.hdr == 0 && applied == 0);        /* no such screen */
    st.vis.hdr = 2;
    { const int want[] = { 3, 4, 1, 2 }; for (int k = 0; k < 4; k++) { dopt_enh_hdr(&st); CHECK(st.vis.hdr == want[k] && applied == want[k]); } }
    printf("DECK|%s|HDR settings\n", fails ? "FAIL" : "PASS");
    return fails != 0;
}
