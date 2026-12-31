/* site.c: the whole static site generator.
 *
 *   site <pages-dir> <wasm-dir> <static-dir> <data-dir> <out-dir> <page.html>...
 *
 * Reads pages/<name>.html, replaces {{token}} and writes one self-contained
 * file per page and language (English at the top, others in nl/ and lt/): styles, fonts and WebAssembly are inside it, so it works
 * behind any proxy and under any path. An unknown token stops the build. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "../content/content.h"

#define N(a) (sizeof(a) / sizeof *(a))
static const char *wasm_dir, *static_dir, *data_dir;
static int lang;

static void die(const char *what, const char *name) {
  fprintf(stderr, "site: %s: %s\n", what, name);
  exit(1);
}

static char *slurp(const char *dir, const char *name, size_t *len) {
  char path[1024];
  if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) die("path too long", name);
  FILE *f = fopen(path, "rb");
  if (!f) die("cannot open", path);
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  rewind(f);
  char *b = malloc((size_t)n + 1);
  if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) die("cannot read", path);
  b[n] = 0;
  fclose(f);
  if (len) *len = (size_t)n;
  return b;
}

static void esc(FILE *o, const char *s) {
  for (; *s; s++) switch (*s) {
    case '&': fputs("&amp;", o); break;
    case '<': fputs("&lt;", o); break;
    case '>': fputs("&gt;", o); break;
    case '"': fputs("&quot;", o); break;
    default: fputc(*s, o);
  }
}

static void base64(FILE *o, const char *dir, const char *name) {
  static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  size_t n;
  unsigned char *b = (unsigned char *)slurp(dir, name, &n);
  for (size_t i = 0; i < n; i += 3) {
    unsigned v = b[i] << 16 | (i + 1 < n ? b[i + 1] << 8 : 0) | (i + 2 < n ? b[i + 2] : 0);
    fputc(t[v >> 18], o);
    fputc(t[v >> 12 & 63], o);
    fputc(i + 1 < n ? t[v >> 6 & 63] : '=', o);
    fputc(i + 2 < n ? t[v & 63] : '=', o);
  }
  free(b);
}

/* the pages in nl/ and lt/ are one step away from files/ */
static void anchor(FILE *o, const char *url, const char *label) {
  fputs("<a href=\"", o);
  if (lang && !strstr(url, "://")) fputs("../", o);
  esc(o, url); fputs("\">", o); esc(o, label); fputs("</a>", o);
}

static const char *say(const char *key) {
  for (size_t i = 0; i < N(phrases); i++) if (!strcmp(phrases[i].key, key)) return phrases[i].say[lang];
  die("unknown phrase", key);
  return 0;
}

/* a phrase with {1}, {2} and {3} filled in */
static void fill(FILE *o, const char *key, const char *a, const char *b, const char *c) {
  const char *with[] = {a, b, c};
  for (const char *s = say(key); *s; s++)
    if (*s == '{' && s[1] >= '1' && s[1] <= '3' && s[2] == '}') { esc(o, with[s[1] - '1']); s += 2; }
    else fputc(*s, o);
}

static const char *number(int n) {
  static char ring[4][16];
  static int i;
  i = (i + 1) % 4;
  snprintf(ring[i], sizeof ring[i], "%d", n);
  return ring[i];
}

static void put_bio(FILE *o) {
  for (size_t i = 0; i < N(bio); i++) { fputs("<p>", o); esc(o, bio[i][lang]); fputs("</p>\n", o); }
}

static void put_links(FILE *o) {
  fputs("<ul class=links>\n", o);
  for (size_t i = 0; i < N(links); i++) {
    fputs("<li><a href=\"", o); esc(o, links[i].url); fputs("\"><b>", o); esc(o, links[i].name);
    fputs("</b> <span>", o); esc(o, links[i].what[lang]); fputs("</span></a></li>\n", o);
  }
  fputs("</ul>\n", o);
}

/* splits a line of a table in data/ in place, returns the next line */
static char *columns(char *line, char **f, int n, const char *name) {
  char *next = strchr(line, '\n');
  if (next) *next++ = 0;
  for (int i = 0; i < n; i++) {
    if (!line) die("too few columns", name);
    f[i] = line;
    if ((line = strchr(line, '\t'))) *line++ = 0;
  }
  return next;
}

/* a pill; with a url it is a button with an arrow */
static void put_pill(FILE *o, const char *css, const char *label, const char *version, const char *url) {
  if (*url) { fprintf(o, "<a class=\"pill-%s pill\" href=\"", css); esc(o, url); fputs("\">", o); } else fprintf(o, "<span class=\"pill-%s pill\">", css);
  esc(o, label);
  if (*version) { fputs(" <small>", o); esc(o, version); fputs("</small>", o); }
  fputs(*url ? "<svg viewBox=\"0 0 12 12\" aria-hidden=true><path d=\"M3 9L9 3M4.5 3H9v4.5\"/></svg></a>" : "</span>", o);
}

static void put_legend(FILE *o) {
  fprintf(o, "<aside class=legend aria-label=\"%s\"><h3>%s</h3><dl>", say("legend"), say("legend"));
  for (int k = 1; k < KINDS; k++) {
    fputs("<dt>", o); put_pill(o, kinds[k].css, kinds[k].name[lang], "", "");
    fputs("</dt><dd>", o); esc(o, kinds[k].meaning[lang]); fputs("</dd>", o);
  }
  fprintf(o, "</dl><p>%s</p></aside>\n", say("legend-link"));
}

/* data/citations.tsv: doi, times cited, page at OpenAlex */
static void put_cited(FILE *o, const char *doi) {
  char *all = slurp(data_dir, "citations.tsv", 0), *line = all, *f[3];
  while (line && *line) {
    line = columns(line, f, 3, "citations.tsv");
    if (strcmp(f[0], doi) || !atoi(f[1])) continue;
    char label[64];
    FILE *m = fmemopen(label, sizeof label, "w");
    fill(m, "cited", f[1], "", "");
    fclose(m);
    put_pill(o, "cited", label, "", f[2]);
  }
  free(all);
}

static void put_papers(FILE *o) {
  fputs("<ol class=papers>\n", o);
  for (size_t i = 0; i < N(papers); i++) {
    const struct paper *p = &papers[i];
    int first = !i || papers[i - 1].year != p->year;
    fprintf(o, "<li id=paper-%zu data-year=%d><span class=\"year%s\">%d</span><div><h3>", i, p->year, first ? "" : " same", p->year);
    if (*p->url) anchor(o, p->url, p->title); else esc(o, p->title);
    fputs("</h3><p class=who>", o);
    esc(o, p->authors);
    fputs("</p><p class=venue>", o);
    esc(o, p->venue[lang]);
    if (*p->id) { fputs(" <span class=id>", o); esc(o, p->id); fputs("</span>", o); }
    fputs("</p><p class=pills>", o);
    put_cited(o, p->id);
    if (p->also) put_pill(o, "more", p->also, "", p->also_url);
    fputs("</p></div></li>\n", o);
  }
  fprintf(o, "</ol>\n<p class=meta>%s</p>\n", say("cited-note"));
}

/* data/repos.tsv: url, commits, first and last day, stars, version, and the commits
 * in equal steps from the first day to the last */
#define CELLS 400
struct repo { char *url, *first, *last, *version, *cells; int commits, stars; };
static struct repo repos[64];
static size_t repo_count;

static void read_repos(void) {
  char *line = slurp(data_dir, "repos.tsv", 0), *f[7];
  while (line && *line && repo_count < N(repos)) {
    line = columns(line, f, 7, "repos.tsv");
    repos[repo_count++] = (struct repo){f[0], f[2], f[3], f[5], f[6], atoi(f[1]), atoi(f[4])};
  }
}

static const struct repo *find_repo(const char *url) {
  for (size_t i = 0; i < repo_count; i++) if (!strcmp(repos[i].url, url)) return &repos[i];
  return 0;
}

static int doublings(int n) { int d = 0; while (n >>= 1) d++; return d; }

/* a row of cells, coloured like the heat field; the busiest one is the warmest, and
 * every colour stands for a number of doublings, so that quiet years stay visible */
static void put_cells(FILE *o, const char *list) {
  int c[CELLS], n = 0, most = 1;
  for (char *s = (char *)list; *s && n < CELLS; n++) {
    c[n] = (int)strtol(s, &s, 10);
    if (c[n] > most) most = c[n];
    s += *s == ',';
  }
  fprintf(o, "<span class=weeks style=\"--n:%d\" role=img aria-label=\"%s\">", n, say("weeks"));
  for (int i = 0; i < n; i++) fprintf(o, "<i class=w%d></i>", !c[i] ? 0 : c[i] == most ? 5 : 1 + 4 * doublings(c[i]) / (doublings(most) + 1));
  fputs("</span>", o);
}

static void put_repo(FILE *o, const struct repo *r) {
  fputs("<p class=git>", o);
  put_cells(o, r->cells);
  fputs("<span>", o);
  if (strcmp(r->first, r->last)) fill(o, "repo", number(r->commits), r->first, r->last); else fill(o, "repo-once", number(r->commits), r->first, "");
  if (r->stars > 0) fill(o, "stars", number(r->stars), "", "");
  fputs("</span></p>", o);
}

/* data/months.txt: the first month, then the commits of all repositories per month */
static void put_activity(FILE *o) {
  char *months = slurp(data_dir, "months.txt", 0), *cells = strchr(months, '\t'), first[5] = "", last[5] = "";
  int all = 0;
  if (!cells) die("no months", "months.txt");
  cells[strcspn(cells, "\n")] = 0;
  for (size_t i = 0; i < repo_count; i++) {
    all += repos[i].commits;
    if (strcmp(repos[i].last, last) > 0) memcpy(last, repos[i].last, 4);
  }
  memcpy(first, months, 4);
  fputs("<div class=\"git all\">", o);
  put_cells(o, cells + 1);
  fprintf(o, "<p class=ends><span>%s</span><span>%s</span></p><p>", first, last);
  fill(o, "activity", number(all), number((int)repo_count), first);
  fputs("</p></div>\n", o);
}

/* data/posts.tsv: see tools/fetch.sh */
enum { WHEN, URL, LANGUAGE, REPLIES, BOOSTS, LIKES, MEDIA, PICTURE, WIDTH, HEIGHT, ALT, TAGS, TEXT, COLUMNS };

static void put_word(FILE *o, const char *s, int n) {
  char word[600];
  if (n >= (int)sizeof word) n = sizeof word - 1;
  memcpy(word, s, (size_t)n);
  word[n] = 0;
  if (!strncmp(word, "https://", 8)) {
    fputs("<a href=\"", o); esc(o, word); fputs("\">", o);
    if (strlen(word) > 38) { char end = word[38]; word[38] = 0; esc(o, word + 8); fputs("…", o); word[38] = end; } else esc(o, word + 8);
    fputs("</a>", o);
  } else if ((*word == '#' || *word == '@') && n > 1) { fputs("<span class=tag>", o); esc(o, word); fputs("</span>", o); }
  else esc(o, word);
}

static void put_said(FILE *o, const char *s) {
  fputs("<p>", o);
  while (*s) {
    int n = 0;
    while (s[n] && s[n] != ' ' && strncmp(s + n, "¶", 2) && strncmp(s + n, "↵", 3)) n++;
    if (n) put_word(o, s, n);
    s += n;
    if (*s == ' ') fputc(*s++, o);
    else if (!strncmp(s, "¶", 2)) fputs("</p><p>", o), s += 2;
    else if (!strncmp(s, "↵", 3)) fputs("<br>", o), s += 3;
  }
  fputs("</p>", o);
}

static void put_count(FILE *o, const char *what, const char *n, const char *path) {
  fprintf(o, "<span class=%s title=\"%s\"><svg viewBox=\"0 0 24 24\" role=img aria-label=\"%s\"><path d=\"%s\"/></svg><b>%s</b></span>", what, say(what), say(what), path, n);
}

static void put_post(FILE *o, char **f, const char *avatar) {
  fputs("<article class=post><div class=by><img class=face alt=\"\" loading=lazy referrerpolicy=no-referrer width=46 height=46 src=\"", o); esc(o, avatar);
  fputs("\"><p><b class=who-name>" ME_NAME "</b> • <a class=when href=\"", o); esc(o, f[URL]);
  fprintf(o, "\"><time datetime=\"%s\">%.10s</time></a><br><span class=handle>" MASTODON_HANDLE "</span></p></div><div class=said lang=\"%s\">", f[WHEN], f[WHEN], f[LANGUAGE]);
  put_said(o, f[TEXT]);
  fprintf(o, "</div><a class=\"media %s\"%s href=\"", f[MEDIA], *f[PICTURE] ? "" : " hidden"); esc(o, f[URL]);
  fprintf(o, "\"><img loading=lazy referrerpolicy=no-referrer width=%s height=%s src=\"", f[WIDTH], f[HEIGHT]); esc(o, f[PICTURE]);
  fputs("\" alt=\"", o); esc(o, f[ALT]); fputs("\"></a><p class=chips>", o);
  for (char *t = f[TAGS]; *t; ) {
    int n = (int)strcspn(t, " ");
    if (n) { char tag[200]; snprintf(tag, sizeof tag, "%.*s", n, t); fputs("<span>", o); esc(o, tag); fputs("</span>", o); }
    t += n + (t[n] == ' ');
  }
  fputs("</p><p class=counts>", o);
  put_count(o, "replies", f[REPLIES], "M12 4a8 8 0 0 0-6.9 12L4 20l4-1.1A8 8 0 1 0 12 4z");
  put_count(o, "boosts", f[BOOSTS], "M4 9.5C5.500 7.500 8 6.500 11 6.500h7m0 0l-3-3m3 3l-3 3M20 14.500c-1.500 2-4 3-7 3H6m0 0l3 3m-3-3l3-3");
  put_count(o, "likes", f[LIKES], "M12 20C6 15.500 3.500 12.500 3.500 9a4.500 4.500 0 0 1 8.500-2 4.500 4.500 0 0 1 8.500 2c0 3.500-2.500 6.500-8.500 11z");
  fputs("</p><div class=thread></div></article>\n", o);
}

static void put_posts(FILE *o) {
  char *line = slurp(data_dir, "posts.tsv", 0), *avatar = slurp(data_dir, "avatar.txt", 0), *f[COLUMNS];
  avatar[strcspn(avatar, "\n")] = 0;
  fputs("<div id=posts>\n", o);
  while (line && *line) {
    line = columns(line, f, COLUMNS, "posts.tsv");
    put_post(o, f, avatar);
  }
  /* the browser fills copies of this one with newer posts and with replies */
  char *none[COLUMNS];
  for (int i = 0; i < COLUMNS; i++) none[i] = "";
  none[WIDTH] = none[HEIGHT] = "0";
  fputs("</div>\n<template id=post>", o);
  put_post(o, none, "data:,");
  fputs("</template>\n", o);
}

static void put_steps(FILE *o) {
  fputs("<ol class=steps>\n", o);
  for (size_t i = 0; i < N(steps); i++) {
    fputs("<li><b>", o); esc(o, steps[i].when[lang]); fputs("</b> <span>", o); esc(o, steps[i].what[lang]);
    if (*steps[i].url) { fputc(' ', o); anchor(o, steps[i].url, say("read")); }
    fputs("</span></li>\n", o);
  }
  fputs("</ol>\n", o);
}

static void put_days(FILE *o) {
  fputs("<ul class=days>\n", o);
  for (size_t i = 0; i < N(days); i++) {
    fputs("<li><span>", o); esc(o, days[i].what[lang]);
    fprintf(o, "</span><i style=\"width:%d%%\"></i><b>€ %d%c%02d</b></li>\n", days[i].cents * 100 / days[0].cents, days[i].cents / 100, lang ? ',' : '.', days[i].cents % 100);
  }
  fputs("</ul>\n", o);
}

static void put_group(FILE *o, enum group g) {
  fputs("<ul class=projects>\n", o);
  for (size_t i = 0; i < N(projects); i++) {
    const struct project *p = &projects[i];
    const struct repo *r = find_repo(p->url);
    if (p->g != g) continue;
    fprintf(o, "<li id=project-%zu><h3>", i);
    anchor(o, p->url, p->name);
    if (r) fprintf(o, strncmp(r->first, r->last, 4) ? " <small>%.4s–%.4s</small>" : " <small>%.4s</small>", r->first, r->last);
    fputs("</h3><p>", o);
    esc(o, p->line[lang]);
    fputs("</p><p class=pills>", o);
    for (int k = 0; k < KINDS && p->pills[k].kind; k++) {
      const struct pill *l = &p->pills[k];
      put_pill(o, kinds[l->kind].css, kinds[l->kind].name[lang], r && l->kind == APP ? r->version : "", l->url);
    }
    if (*p->more_url) put_pill(o, "more", p->more[lang], "", p->more_url);
    fputs("</p>", o);
    if (r) put_repo(o, r);
    fputs("</li>\n", o);
  }
  fputs("</ul>\n", o);
}

/* relative links, so that they survive any proxy */
static void put_languages(FILE *o) {
  for (int l = 0; l < LANGS; l++)
    fprintf(o, "<a href=\"%s%s%s\" hreflang=%s lang=%s title=\"%s\"%s>%s</a>", l == lang ? "./" : lang ? "../" : "", l && l != lang ? lang_code[l] : "",
            l && l != lang ? "/" : "", lang_code[l], lang_code[l], lang_name[l], l == lang ? " aria-current=true" : "", lang_code[l]);
}

static void put_alternates(FILE *o) {
  for (int l = 0; l < LANGS; l++)
    fprintf(o, "<link rel=alternate hreflang=%s href=\"" SITE "%s%s\">\n", lang_code[l], l ? lang_code[l] : "", l ? "/" : "");
  fputs("<link rel=alternate hreflang=x-default href=\"" SITE "\">\n", o);
}

static void expand(FILE *o, char *s);

static void token(FILE *o, const char *t) {
  int g;
  if      (!strcmp(t, "name"))     esc(o, ME_NAME);
  else if (!strcmp(t, "motto"))    esc(o, ME_MOTTO);
  else if (!strcmp(t, "bio"))      put_bio(o);
  else if (!strcmp(t, "links"))    put_links(o);
  else if (!strcmp(t, "papers"))   put_papers(o);
  else if (!strcmp(t, "old-site")) esc(o, OLD_SITE);
  else if (sscanf(t, "group:%d", &g) == 1 && g >= 0 && g < GROUPS) put_group(o, g);
  else if (sscanf(t, "group-name:%d", &g) == 1 && g >= 0 && g < GROUPS) esc(o, group_name[g][lang]);
  else if (!strcmp(t, "activity")) put_activity(o);
  else if (!strcmp(t, "legend"))   put_legend(o);
  else if (!strcmp(t, "posts"))    put_posts(o);
  else if (!strcmp(t, "steps"))    put_steps(o);
  else if (!strcmp(t, "days"))     put_days(o);
  else if (!strcmp(t, "days-url")) esc(o, DAYS_URL);
  else if (!strcmp(t, "mastodon-url")) esc(o, MASTODON_URL);
  else if (!strcmp(t, "mastodon-host")) esc(o, MASTODON_HOST);
  else if (!strcmp(t, "mastodon-id")) esc(o, MASTODON_ID);
  else if (!strcmp(t, "contact-key")) esc(o, CONTACT_KEY);
  else if (!strcmp(t, "lang"))     fputs(lang_code[lang], o);
  else if (!strcmp(t, "languages"))  put_languages(o);
  else if (!strcmp(t, "alternates")) put_alternates(o);
  else if (!strncmp(t, "t:", 2))   esc(o, say(t + 2));
  else if (!strncmp(t, "wasm:", 5)) base64(o, wasm_dir, t + 5);
  else if (!strncmp(t, "font:", 5)) { fputs("data:font/woff2;base64,", o); base64(o, static_dir, t + 5); }
  else if (!strncmp(t, "icon:", 5)) { fputs("data:image/svg+xml;base64,", o); base64(o, static_dir, t + 5); }
  else if (!strcmp(t, "root"))     fputs(lang ? "../" : "", o);
  else if (!strncmp(t, "file:", 5)) { char *b = slurp(static_dir, t + 5, 0); expand(o, b); free(b); }
  else die("unknown token", t);
}

/* prints s with its tokens replaced; s is used up */
static void expand(FILE *o, char *s) {
  char *a, *b;
  while ((a = strstr(s, "{{")) && (b = strstr(a, "}}"))) {
    fwrite(s, 1, (size_t)(a - s), o);
    *b = 0;
    token(o, a + 2);
    s = b + 2;
  }
  fputs(s, o);
}

int main(int argc, char **argv) {
  if (argc < 7) die("usage", "site <pages> <wasm> <static> <data> <out> <page.html>...");
  wasm_dir = argv[2];
  static_dir = argv[3];
  data_dir = argv[4];
  read_repos();
  for (lang = 0; lang < LANGS; lang++) for (int i = 6; i < argc; i++) {
    char path[1024], *page = slurp(argv[1], argv[i], 0);
    int n = snprintf(path, sizeof path, "%s/%s", argv[5], lang ? lang_code[lang] : "");
    mkdir(path, 0755);
    snprintf(path + n, sizeof path - (size_t)n, "%s%s", lang ? "/" : "", argv[i]);
    FILE *o = fopen(path, "wb");
    if (!o) die("cannot write", path);
    expand(o, page);
    printf("%s  %ld bytes\n", path, ftell(o));
    if (fclose(o)) die("cannot write", path);
    free(page);
  }
  if (!*CONTACT_KEY) fputs("site: note: CONTACT_KEY is empty, the contact form is not connected\n", stderr);
  return 0;
}
