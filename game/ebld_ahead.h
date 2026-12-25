/* ====================================================================================
 *  ebld_ahead.h -- while a mission loads, its textures are unpacked on all the cores.
 *
 *  Loading puts the buildings' textures on the card one after the other: read from its file,
 *  inflated, its specular map made, sent. All but the last of these is a job the texture
 *  worker already does on a thread of its own in play (ebld_mod.h, ebld_async_run), from
 *  copies and into its own memory. On a Steam Deck they took 2 of the 3 seconds a mission
 *  with a full base spent here, on one core of eight threads.
 *
 *  So the next few textures the loading loops will want are handed to threads beforehand,
 *  and ebld_resident_load takes the finished job where it would have done the work, waiting
 *  for it when it is still running. The same bytes reach the same GL calls in the same order.
 *  Nothing is left running when loading ends. On a Steam Deck, or with OPENCNC3D_EBLD_AHEAD=n
 *  for n threads (0 for none): each holds up to 50 MB while it works.
 * ==================================================================================== */
#ifndef OPENCNC3D_EBLD_AHEAD_H
#define OPENCNC3D_EBLD_AHEAD_H

struct EbldAhead { EbldAsyncJob* job; SDL_Thread* thread; };
static std::vector<EbldAhead> g_ebldAhead;
static unsigned g_ebldAheadTaken = 0, g_ebldAheadUnused = 0;

static size_t ebld_ahead_threads(void)
{
    static int n = -1;
    if (n < 0) {
        const char* e = getenv("OPENCNC3D_EBLD_AHEAD");
        n = e && *e ? atoi(e) : deck_running() ? SDL_GetCPUCount() - 2 : 0;
        if (n > 6) n = 6;
        if (n < 0 || !ebld_async_on()) n = 0;
    }
    return (size_t)n;
}
static void ebld_ahead_start(int index, size_t t)
{
    for (const EbldAhead& a : g_ebldAhead)
        if (a.job->model == index && a.job->texture == t) return;
    EbldAsyncJob* J = ebld_async_make(index, t);
    if (!J) return;
    J->ahead = true;
    try { g_ebldAhead.reserve(g_ebldAhead.size() + 1); }
    catch (const std::bad_alloc&) { delete J; return; }
    EbldAhead a = { J, SDL_CreateThread(ebld_async_run, "ebldahead", J) };
    if (a.thread) g_ebldAhead.push_back(a);
    else delete J;
}
/* What the preparation's own walk (ebld_prepare_step_impl) will reach next, in its order. */
static void ebld_ahead_fill(void)
{
    const size_t room = ebld_ahead_threads();
    if (g_ebldAhead.size() >= room) return;
    for (int phase = 0; phase < 3; phase += 2)
    for (int index : g_ebldPrepare.models) {
        if (index < 0 || index >= (int)g_ebld.size()) continue;
        const EbldModel& M = g_ebld[index];
        if (!M.attached || M.texOwner >= 0) continue;
        for (size_t t = 0; t < M.tex.size(); t++) {
            if ((phase == 0) != ebld_prepare_is_required(index, M, t)) continue;
            if ((size_t)M.tex0 + t >= g_pack.tex.size() || g_pack.tex[M.tex0 + t].gl) continue;
            if (g_ebldPrepare.rejected.count(((uint64_t)(unsigned)index << 32) | (uint64_t)t)) continue;
            ebld_ahead_start(index, t);
            if (g_ebldAhead.size() >= room) return;
        }
    }
}
/* The job for texture t of M, finished, or NULL when none was started (ebld_async_take). */
static EbldAsyncJob* ebld_ahead_take(const EbldModel& M, size_t t)
{
    for (size_t i = 0; i < g_ebldAhead.size(); i++) {
        EbldAsyncJob* J = g_ebldAhead[i].job;
        if (J->texture != t || J->model < 0 || (size_t)J->model >= g_ebld.size()
            || &g_ebld[(size_t)J->model] != &M) continue;
        SDL_WaitThread(g_ebldAhead[i].thread, NULL);
        g_ebldAhead.erase(g_ebldAhead.begin() + i);
        if (ebld_async_matches(J, M, t)) { g_ebldAheadTaken++; return J; }
        delete J;
        return NULL;
    }
    return NULL;
}
/* The end of loading: whatever is still out is waited for and let go. */
struct EbldAheadScope {
    ~EbldAheadScope()
    {
        for (EbldAhead& a : g_ebldAhead) {
            SDL_WaitThread(a.thread, NULL);
            delete a.job;
            g_ebldAheadUnused++;
        }
        g_ebldAhead.clear();
    }
};
#endif
