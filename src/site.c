/* site.c: the whole static site generator.
 *
 *   site <pages-dir> <wasm-dir> <static-dir> <data-dir> <out-dir> <page.html>...
 *
 * Reads pages/<name>.html, replaces {{token}} and writes one self-contained
 * file per page: styles, fonts and WebAssembly are inside it, so it works
 * behind any proxy and under any path. An unknown token stops the build. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../content/content.h"

#define N(a) (sizeof(a) / sizeof *(a))
static const char *wasm_dir, *static_dir, *data_dir;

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

static void anchor(FILE *o, const char *url, const char *text) {
  fputs("<a href=\"", o); esc(o, url); fputs("\">", o); esc(o, text); fputs("</a>", o);
}

static void put_bio(FILE *o) {
  for (size_t i = 0; i < N(bio); i++) { fputs("<p>", o); esc(o, bio[i]); fputs("</p>\n", o); }
}

static void put_links(FILE *o) {
  fputs("<ul class=links>\n", o);
  for (size_t i = 0; i < N(links); i++) {
    fputs("<li><a href=\"", o); esc(o, links[i].url); fputs("\"><b>", o); esc(o, links[i].name);
    fputs("</b> <span>", o); esc(o, links[i].what); fputs("</span></a></li>\n", o);
  }
  fputs("</ul>\n", o);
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
    esc(o, p->venue);
    if (*p->id) { fputs(" <span class=id>", o); esc(o, p->id); fputs("</span>", o); }
    fputs("</p></div></li>\n", o);
  }
  fputs("</ol>\n", o);
}

/* data/repos.tsv: url, commits, last commit, stars, 52 weekly counts */
#define WEEKS 52
struct repo { char *url; int commits, stars, week[WEEKS]; char *last; };
static struct repo repos[64];
static size_t repo_count;

static void read_repos(void) {
  char *line = slurp(data_dir, "repos.tsv", 0);
  while (line && *line && repo_count < N(repos)) {
    struct repo *r = &repos[repo_count++];
    char *next = strchr(line, '\n'), *f[5];
    if (next) *next++ = 0;
    for (int i = 0; i < 5; i++) {
      f[i] = line;
      line = strchr(line, '\t');
      if (line) *line++ = 0; else if (i < 4) die("too few columns", "repos.tsv");
    }
    r->url = f[0]; r->commits = atoi(f[1]); r->last = f[2]; r->stars = atoi(f[3]);
    char *c = f[4];
    for (int i = 0; i < WEEKS; i++) r->week[i] = (int)strtol(c, &c, 10), c += *c == ',';
    line = next;
  }
}

/* a year of commits, one cell a week, coloured like the heat field */
static void put_weeks(FILE *o, const int *week) {
  fputs("<span class=weeks role=img aria-label=\"Commits per week, last twelve months\">", o);
  for (int i = 0; i < WEEKS; i++) {
    int c = week[i];
    fprintf(o, "<i class=w%d></i>", c >= 60 ? 5 : c >= 25 ? 4 : c >= 8 ? 3 : c >= 3 ? 2 : c > 0);
  }
  fputs("</span>", o);
}

static void put_repo(FILE *o, const char *url) {
  for (size_t i = 0; i < repo_count; i++) {
    const struct repo *r = &repos[i];
    int busy = 0;
    if (strcmp(r->url, url)) continue;
    for (int w = 0; w < WEEKS; w++) busy |= r->week[w];
    fputs("<p class=git>", o);
    if (busy) put_weeks(o, r->week);
    fprintf(o, "<span>%d commits, last on %s", r->commits, r->last);
    if (r->stars > 0) fprintf(o, ", %d star%s", r->stars, r->stars == 1 ? "" : "s");
    fputs("</span></p>", o);
  }
}

static void put_activity(FILE *o) {
  int week[WEEKS] = {0}, year = 0, all = 0;
  for (size_t i = 0; i < repo_count; i++) {
    all += repos[i].commits;
    for (int w = 0; w < WEEKS; w++) week[w] += repos[i].week[w], year += repos[i].week[w];
  }
  fputs("<div class=\"git all\">", o);
  put_weeks(o, week);
  fprintf(o, "<p>%d commits in %zu public repositories, %d of them in the last twelve months. Every cell is a week, warmer is busier.</p></div>\n", all, repo_count, year);
}

/* data/posts.tsv: date, url, text */
static void put_posts(FILE *o) {
  char *line = slurp(data_dir, "posts.tsv", 0);
  fputs("<ul class=posts id=posts>\n", o);
  while (line && *line) {
    char *next = strchr(line, '\n'), *url, *text;
    if (next) *next++ = 0;
    if (!(url = strchr(line, '\t')) || !(text = strchr(url + 1, '\t'))) die("too few columns", "posts.tsv");
    *url++ = *text++ = 0;
    fputs("<li><p>", o); esc(o, text); fputs("</p><p class=meta><a href=\"", o); esc(o, url);
    fputs("\">", o); esc(o, line); fputs("</a></p></li>\n", o);
    line = next;
  }
  fputs("</ul>\n", o);
}

static void put_steps(FILE *o) {
  fputs("<ol class=steps>\n", o);
  for (size_t i = 0; i < N(steps); i++) {
    fputs("<li><b>", o); esc(o, steps[i].when); fputs("</b> <span>", o); esc(o, steps[i].what);
    if (*steps[i].url) { fputc(' ', o); anchor(o, steps[i].url, "Read it"); }
    fputs("</span></li>\n", o);
  }
  fputs("</ol>\n", o);
}

static void put_days(FILE *o) {
  fputs("<ul class=days>\n", o);
  for (size_t i = 0; i < N(days); i++) {
    fputs("<li><span>", o); esc(o, days[i].what);
    fprintf(o, "</span><i style=\"width:%d%%\"></i><b>€ %d.%02d</b></li>\n", days[i].cents * 100 / days[0].cents, days[i].cents / 100, days[i].cents % 100);
  }
  fputs("</ul>\n", o);
}

static void put_group(FILE *o, enum group g) {
  fputs("<ul class=projects>\n", o);
  for (size_t i = 0; i < N(projects); i++) {
    const struct project *p = &projects[i];
    if (p->g != g) continue;
    int a = (int)p->from, b = (int)(p->to - 1e-6);
    fprintf(o, "<li id=project-%zu><h3>", i);
    anchor(o, p->url, p->name);
    fputs("</h3><p>", o);
    esc(o, p->line);
    fprintf(o, "</p><p class=meta><span>%d", a);
    if (b > a) fprintf(o, "–%d", b);
    fputs("</span>", o);
    if (*p->more) { fputc(' ', o); anchor(o, p->more_url, p->more); }
    fputs("</p>", o);
    put_repo(o, p->url);
    fputs("</li>\n", o);
  }
  fputs("</ul>\n", o);
}

static void token(FILE *o, const char *t) {
  int g;
  if      (!strcmp(t, "name"))     esc(o, ME_NAME);
  else if (!strcmp(t, "motto"))    esc(o, ME_MOTTO);
  else if (!strcmp(t, "bio"))      put_bio(o);
  else if (!strcmp(t, "links"))    put_links(o);
  else if (!strcmp(t, "papers"))   put_papers(o);
  else if (!strcmp(t, "old-site")) esc(o, OLD_SITE);
  else if (sscanf(t, "group:%d", &g) == 1 && g >= 0 && g < GROUPS) put_group(o, g);
  else if (sscanf(t, "group-name:%d", &g) == 1 && g >= 0 && g < GROUPS) esc(o, group_name[g]);
  else if (!strcmp(t, "activity")) put_activity(o);
  else if (!strcmp(t, "posts"))    put_posts(o);
  else if (!strcmp(t, "steps"))    put_steps(o);
  else if (!strcmp(t, "days"))     put_days(o);
  else if (!strcmp(t, "days-url")) esc(o, DAYS_URL);
  else if (!strcmp(t, "mastodon-url")) esc(o, MASTODON_URL);
  else if (!strcmp(t, "mastodon-api")) esc(o, "https://" MASTODON_HOST "/api/v1/accounts/" MASTODON_ID "/statuses?limit=20&exclude_replies=true&exclude_reblogs=true");
  else if (!strcmp(t, "contact-key")) esc(o, CONTACT_KEY);
  else if (!strncmp(t, "wasm:", 5)) base64(o, wasm_dir, t + 5);
  else if (!strncmp(t, "font:", 5)) { fputs("data:font/woff2;base64,", o); base64(o, static_dir, t + 5); }
  else if (!strncmp(t, "file:", 5)) { char *b = slurp(static_dir, t + 5, 0); fputs(b, o); free(b); }
  else die("unknown token", t);
}

int main(int argc, char **argv) {
  if (argc < 7) die("usage", "site <pages> <wasm> <static> <data> <out> <page.html>...");
  wasm_dir = argv[2];
  static_dir = argv[3];
  data_dir = argv[4];
  read_repos();
  for (int i = 6; i < argc; i++) {
    char path[1024], *page = slurp(argv[1], argv[i], 0), *s = page, *a, *b;
    snprintf(path, sizeof path, "%s/%s", argv[5], argv[i]);
    FILE *o = fopen(path, "wb");
    if (!o) die("cannot write", path);
    while ((a = strstr(s, "{{")) && (b = strstr(a, "}}"))) {
      fwrite(s, 1, (size_t)(a - s), o);
      *b = 0;
      token(o, a + 2);
      s = b + 2;
    }
    fputs(s, o);
    printf("%s  %ld bytes\n", path, ftell(o));
    if (fclose(o)) die("cannot write", path);
    free(page);
  }
  if (!*CONTACT_KEY) fputs("site: note: CONTACT_KEY is empty, the contact form is not connected\n", stderr);
  return 0;
}
