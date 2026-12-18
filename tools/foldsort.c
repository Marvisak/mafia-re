/* The qsort of tools/foldlink.py's linker (MSVCRF.dll): VC6's qsort, which MSVCRQ.dll has (tools/linkq.py), and
 * after LINK's sort of the function COMDATs it folds, two copies of a folded group exchanged where a table asks for
 * the other copy to survive.
 *
 * LINK keeps the first copy of each group of identical functions in sorted order. The file FOLDLINK_SWAPS names has
 * the number of function COMDATs in the objects (LINK sorts them with a few import thunks of its own behind them:
 * the first call with that many pointers or up to 64 more is the one; any other is left alone), the number of
 * groups, then for each group
 *
 *     k m1 .. mk  t
 *
 * its members' indices in the array as LINK passes it (the load order) and the copy to keep. Where another member
 * comes first after the sort, it changes places with the copy to keep: the two have the same bytes and the same
 * key, so every other entry stays where the sort put it. The file FOLDLINK_LOG names gets a line for the call and
 * one for each group ("kept" or "swapped"), which foldlink.py checks.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

typedef void (__cdecl *QSORT)(void *, size_t, size_t, int (__cdecl *)(const void *, const void *));

void __cdecl qsort(void *base, size_t num, size_t width, int (__cdecl *comp)(const void *, const void *))
{
    static QSORT vc6_qsort;
    static int done;
    const char *swaps = getenv("FOLDLINK_SWAPS"), *log_name = getenv("FOLDLINK_LOG");
    FILE *f, *log;
    int want = -1, groups = 0, g, k, t, i, j, first;
    void **in, **array = (void **)base, *x;
    int *pos, *member;

    if (!vc6_qsort)
        vc6_qsort = (QSORT)GetProcAddress(LoadLibraryA("MSVCRQ.dll"), "qsort");
    f = swaps ? fopen(swaps, "r") : NULL;
    if (f)
        fscanf(f, "%d %d", &want, &groups);
    if (!f || done || width != sizeof(void *) || (int)num < want || (int)num > want + 64) {
        vc6_qsort(base, num, width, comp);
        if (f)
            fclose(f);
        return;
    }
    done = 1;
    in = (void **)malloc(num * sizeof(void *));
    pos = (int *)malloc(num * sizeof(int));
    member = (int *)malloc(num * sizeof(int));
    memcpy(in, base, num * sizeof(void *));
    vc6_qsort(base, num, width, comp);
    /* pos[index in the array as passed] = index after the sort */
    for (i = 0; i < (int)num; i++) {
        for (j = 0; j < (int)num; j++)
            if (array[j] == in[i])
                break;
        pos[i] = j;
    }
    log = log_name ? fopen(log_name, "a") : NULL;
    if (log)
        fprintf(log, "sorted %d\n", (int)num);
    for (g = 0; g < groups; g++) {
        fscanf(f, "%d", &k);
        for (i = 0; i < k; i++)
            fscanf(f, "%d", &member[i]);
        fscanf(f, "%d", &t);
        first = member[0];
        for (i = 1; i < k; i++)
            if (pos[member[i]] < pos[first])
                first = member[i];
        if (first != t) {
            x = array[pos[first]];
            array[pos[first]] = array[pos[t]];
            array[pos[t]] = x;
            i = pos[first];
            pos[first] = pos[t];
            pos[t] = i;
        }
        if (log)
            fprintf(log, "group %d %s\n", g, first != t ? "swapped" : "kept");
    }
    if (log)
        fclose(log);
    fclose(f);
    free(in);
    free(pos);
    free(member);
}
