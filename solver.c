#include "solver.h"

static const int e_legal[] = {1, 2, 3, 4, 5, 6, 8, 12, 16};
#define NELEM (sizeof(e_legal) / sizeof(e_legal[0]))

static int nearest_E(double est)
{
    int best = e_legal[0];
    double gap = 1e9;
    int i;
    for (i = 0; i < (int)NELEM; i++) {
        double g = est - e_legal[i];
        if (g < 0) g = -g;
        if (g < gap) { gap = g; best = e_legal[i]; }
    }
    return best;
}

void solve(void)
{
    int b, s, E, policy, wa;
    int B, S, best_sp, h_min;
    int sp, j, k, r, i, hits;
    double alive;

    /* 1. 块偏移位数 b */
    cache_flush();
    cache_load(0);
    b = 0;
    while (b < 31 && cache_load(1u << b))
        b++;
    B = 1u << b;

    /* 2. 写分配 */
    cache_flush();
    cache_store(0x10000u);
    wa = cache_load(0x10000u);

    /* 3. 候选组数扫描：逆序回读，残留最少的假设组数最接近真实 S */
    h_min = 18;
    best_sp = 1;
    for (sp = 1; sp <= 9; sp++) {
        unsigned Sp = 1u << sp;
        int h = 0;
        cache_flush();
        for (j = 0; j < 18; j++)
            cache_load((unsigned)j * Sp * B);
        for (j = 17; j >= 0; j--)
            if (cache_load((unsigned)j * Sp * B))
                h++;
        if (h < h_min || (h == h_min && sp < best_sp)) {
            h_min = h;
            best_sp = sp;
        }
    }
    s = best_sp;
    S = 1u << s;

    /* 4. 相联度 E：逐位置多轮存活率，期望存活块数 ≈ E（对三种策略统一成立） */
    alive = 0.0;
    {
        const int K = 16, R = 20;
        for (k = 0; k < K; k++) {
            int a = 0;
            for (r = 0; r < R; r++) {
                cache_flush();
                for (j = 0; j < K; j++)
                    cache_load((unsigned)j * S * B);
                if (cache_load((unsigned)k * S * B))
                    a++;
            }
            alive += (double)a / R;
        }
    }
    E = nearest_E(alive);

    /* 5. 替换策略 */
    if (E == 1) {
        policy = POLICY_LRU;
    } else {
        hits = 0;
        for (r = 0; r < 16; r++) {
            cache_flush();
            for (i = 0; i < E; i++)
                cache_load((unsigned)i * S * B);
            cache_load(0);                 /* 刷新 Q0 的 LRU 时间戳 */
            cache_load((unsigned)E * S * B);
            if (cache_load(0))
                hits++;
        }
        {
            double rr = hits / 16.0;
            if (rr >= 0.95)
                policy = POLICY_LRU;
            else if (rr <= 0.05)
                policy = POLICY_FIFO;
            else
                policy = POLICY_RANDOM;
        }
    }

    report(b, s, E, policy, wa);
}
