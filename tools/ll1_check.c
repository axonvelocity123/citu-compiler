#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SYMS 200
#define MAX_ALTS 16
#define MAX_LEN 12

typedef struct {
    int len;
    int sym[MAX_LEN];
} Alt;

typedef struct {
    int nalts;
    Alt alts[MAX_ALTS];
} Rule;

static char *names[MAX_SYMS];
static int nsyms;
static Rule rules[MAX_SYMS];
static int order[MAX_SYMS];
static int norder;
static unsigned char first[MAX_SYMS][MAX_SYMS];
static unsigned char follow[MAX_SYMS][MAX_SYMS];
static int table[MAX_SYMS][MAX_SYMS];
static int eps;
static int end_mark;

static int intern(const char *name)
{
    for (int i = 0; i < nsyms; i++) {
        if (strcmp(names[i], name) == 0) {
            return i;
        }
    }
    names[nsyms] = malloc(strlen(name) + 1);
    strcpy(names[nsyms], name);
    return nsyms++;
}

static int is_rule(int sym)
{
    return rules[sym].nalts > 0;
}

static int load(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        return -1;
    }
    char line[512];
    while (fgets(line, sizeof line, f)) {
        char *arrow = strstr(line, "->");
        if (!arrow) {
            continue;
        }
        *arrow = '\0';
        char *left = strtok(line, " \t\n");
        int lhs = intern(left);
        order[norder++] = lhs;
        Rule *rule = &rules[lhs];
        Alt *alt = &rule->alts[rule->nalts++];
        alt->len = 0;
        for (char *tok = strtok(arrow + 2, " \t\n"); tok; tok = strtok(NULL, " \t\n")) {
            if (strcmp(tok, "|") == 0) {
                alt = &rule->alts[rule->nalts++];
                alt->len = 0;
            } else {
                alt->sym[alt->len++] = intern(tok);
            }
        }
    }
    fclose(f);
    return 0;
}

static int first_of_seq(const int *seq, int len, unsigned char *out)
{
    memset(out, 0, MAX_SYMS);
    for (int i = 0; i < len; i++) {
        int sym = seq[i];
        if (sym == eps) {
            continue;
        }
        if (!is_rule(sym)) {
            out[sym] = 1;
            return 0;
        }
        for (int t = 0; t < nsyms; t++) {
            if (first[sym][t] && t != eps) {
                out[t] = 1;
            }
        }
        if (!first[sym][eps]) {
            return 0;
        }
    }
    return 1;
}

static int merge(unsigned char *into, const unsigned char *from)
{
    int changed = 0;
    for (int t = 0; t < nsyms; t++) {
        if (from[t] && !into[t]) {
            into[t] = 1;
            changed = 1;
        }
    }
    return changed;
}

static void compute_first(void)
{
    int changed = 1;
    unsigned char got[MAX_SYMS];
    while (changed) {
        changed = 0;
        for (int r = 0; r < norder; r++) {
            int n = order[r];
            for (int a = 0; a < rules[n].nalts; a++) {
                const Alt *alt = &rules[n].alts[a];
                int nullable = first_of_seq(alt->sym, alt->len, got);
                if (nullable) {
                    got[eps] = 1;
                }
                if (merge(first[n], got)) {
                    changed = 1;
                }
            }
        }
    }
}

static void compute_follow(int start)
{
    follow[start][end_mark] = 1;
    int changed = 1;
    unsigned char got[MAX_SYMS];
    while (changed) {
        changed = 0;
        for (int r = 0; r < norder; r++) {
            int n = order[r];
            for (int a = 0; a < rules[n].nalts; a++) {
                const Alt *alt = &rules[n].alts[a];
                for (int i = 0; i < alt->len; i++) {
                    int sym = alt->sym[i];
                    if (!is_rule(sym)) {
                        continue;
                    }
                    int nullable = first_of_seq(alt->sym + i + 1, alt->len - i - 1, got);
                    if (nullable) {
                        merge(got, follow[n]);
                    }
                    if (merge(follow[sym], got)) {
                        changed = 1;
                    }
                }
            }
        }
    }
}

static int by_name(const void *a, const void *b)
{
    return strcmp(names[*(const int *)a], names[*(const int *)b]);
}

static void print_set(const unsigned char *set, char *buf)
{
    int ids[MAX_SYMS];
    int n = 0;
    for (int t = 0; t < nsyms; t++) {
        if (set[t]) {
            ids[n++] = t;
        }
    }
    qsort(ids, (size_t)n, sizeof(int), by_name);
    buf[0] = '\0';
    for (int i = 0; i < n; i++) {
        if (i) {
            strcat(buf, " ");
        }
        strcat(buf, names[ids[i]]);
    }
}

static void print_alt(const Alt *alt)
{
    for (int i = 0; i < alt->len; i++) {
        printf(i ? " %s" : "%s", names[alt->sym[i]]);
    }
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "tools/grammar.txt";
    eps = intern("eps");
    end_mark = intern("$");
    if (load(path) != 0) {
        fprintf(stderr, "cannot read %s\n", path);
        return 2;
    }
    compute_first();
    compute_follow(order[0]);

    int conflicts[64][4];
    int nconf = 0;
    int entries = 0;
    unsigned char keys[MAX_SYMS];
    for (int r = 0; r < norder; r++) {
        int n = order[r];
        for (int a = 0; a < rules[n].nalts; a++) {
            const Alt *alt = &rules[n].alts[a];
            int nullable = first_of_seq(alt->sym, alt->len, keys);
            if (nullable) {
                merge(keys, follow[n]);
            }
            for (int t = 0; t < nsyms; t++) {
                if (!keys[t]) {
                    continue;
                }
                if (table[n][t] && table[n][t] != a + 1) {
                    conflicts[nconf][0] = n;
                    conflicts[nconf][1] = t;
                    conflicts[nconf][2] = table[n][t] - 1;
                    conflicts[nconf][3] = a;
                    nconf++;
                }
                if (!table[n][t]) {
                    entries++;
                }
                table[n][t] = a + 1;
            }
        }
    }

    printf("%-16s%-70s%s\n", "non-terminal", "FIRST", "FOLLOW");
    char f[2048];
    char g[2048];
    for (int r = 0; r < norder; r++) {
        int n = order[r];
        print_set(first[n], f);
        print_set(follow[n], g);
        printf("%-16s%-70s%s\n", names[n], f, g);
    }
    printf("\n");
    if (nconf) {
        printf("%d conflict(s), grammar is not LL(1)\n", nconf);
        for (int c = 0; c < nconf; c++) {
            int n = conflicts[c][0];
            int t = conflicts[c][1];
            printf("  %s on %s: ", names[n], names[t]);
            print_alt(&rules[n].alts[conflicts[c][2]]);
            printf("  |  ");
            print_alt(&rules[n].alts[conflicts[c][3]]);
            printf("\n");
        }
        return 1;
    }
    printf("no conflicts, %d table entries, grammar is LL(1)\n", entries);
    return 0;
}
