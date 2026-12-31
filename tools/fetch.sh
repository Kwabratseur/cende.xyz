#!/usr/bin/env bash
# Refreshes data/: the latest Mastodon posts, how often publications are cited, and the
# history of every repository in content/content.h. What cannot be reached keeps its previous value.
# Needs curl, jq and git. GITHUB_TOKEN is optional and only used to read stars.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT

id=$(sed -n 's/^#define MASTODON_ID *"\(.*\)"/\1/p' content/content.h)
host=$(sed -n 's/^#define MASTODON_HOST *"\(.*\)"/\1/p' content/content.h)
# One line per post: time, url, language, replies, boosts, likes, kind of picture,
# picture, width, height, description, tags, text. In the text ¶ starts a new
# paragraph and ↵ a new line. Only your own public posts are stored; replies of
# others are read live by the page, so what they delete is gone here too.
if curl -fsS -m 30 "https://$host/api/v1/accounts/$id/statuses?limit=20&exclude_replies=true&exclude_reblogs=true" > "$tmp/posts.json" &&
  jq -r '[.[] | select(.visibility == "public" and .sensitive == false)][:3][]
    | (.content | gsub("[\\s¶↵]+"; " ") | gsub("</p> *<p>"; "¶") | gsub("<br ?/?>"; "↵") | gsub("<[^>]+>"; "")
       | gsub("&#39;|&apos;"; "\u0027") | gsub("&quot;"; "\"") | gsub("&lt;"; "<") | gsub("&gt;"; ">") | gsub("&nbsp;"; " ") | gsub("&amp;"; "&")) as $t
    | ($t | [match("(^|¶)( *#[^ ¶↵]+)+ *$").string] | first // "") as $tags
    | (.media_attachments[0] // {}) as $m
    | [.created_at, .url, .language // "", .replies_count, .reblogs_count, .favourites_count,
       $m.type // "", $m.preview_url // "", $m.meta.small.width // 0, $m.meta.small.height // 0, ($m.description // "" | gsub("\\s+"; " ")),
       ($tags | gsub("[¶ ]+"; " ")), ($t[:($t | length) - ($tags | length)])] | map(tostring | gsub("\t"; " ")) | join("\t")' "$tmp/posts.json" > "$tmp/posts" && [ -s "$tmp/posts" ]
then
  mv "$tmp/posts" data/posts.tsv
  jq -r '.[0].account | .avatar_static' "$tmp/posts.json" > data/avatar.txt
else echo "fetch: Mastodon not reached, keeping the old posts" >&2; fi

# How often the publications are cited, according to OpenAlex. What is not found keeps its old count.
touch data/citations.tsv
for doi in $(sed -n '/papers\[\]/,/^};/p' content/content.h | grep -oE '"10\.[0-9]+/[^" ]+"' | tr -d '"' | sort -u); do
  curl -fsS -m 20 "https://api.openalex.org/works/doi:$doi?select=id,cited_by_count" 2>/dev/null |
    jq -r --arg doi "$doi" '[$doi, .cited_by_count, .id] | map(tostring) | join("\t")' || grep -F "$doi	" data/citations.tsv || true
done > "$tmp/citations"
[ -s "$tmp/citations" ] && mv "$tmp/citations" data/citations.tsv

# Every repository from its first commit on, in at most 60 steps.
one() {   # url -> url, commits, first day, last day, stars, newest version, commits per step
  local url=$1 dir="$tmp/git.$2" stars version
  if ! git clone -q --bare --filter=tree:0 "$url" "$dir" 2>/dev/null; then touch "$tmp/missed"; grep -F "$url	" data/repos.tsv || true; return; fi
  stars=$(curl -fsS -m 20 ${GITHUB_TOKEN:+-H "Authorization: Bearer $GITHUB_TOKEN"} "${url/github.com/api.github.com/repos}" 2>/dev/null | jq -r '.stargazers_count // empty' || true)
  version=$(git -C "$dir" tag --sort=-v:refname | grep -m1 -E '^v?[0-9]' || true)
  TZ=UTC git -C "$dir" log --date=format-local:%Y-%m --format=%cd > "$tmp/months.$2"
  TZ=UTC git -C "$dir" log --date=short-local --format='%ct %cd' | sort -n | awk -v url="$url" -v stars="${stars:--1}" -v version="$version" '
    { t[NR] = $1; d[NR] = $2 }
    END { days = int(t[NR] / 86400) - int(t[1] / 86400) + 1; n = days < 60 ? days : 60; from = int(t[1] / 86400)
          for (i = 1; i <= NR; i++) c[int((int(t[i] / 86400) - from) * n / days)]++
          printf "%s\t%d\t%s\t%s\t%d\t%s\t", url, NR, d[1], d[NR], stars, version
          for (i = 0; i < n; i++) printf "%s%d", i ? "," : "", c[i]; print "" }'
}
touch data/repos.tsv
i=0
for url in $(grep -oE '^ *"https://github.com/[^/"]+/[^/"]+"' content/content.h | tr -d ' "' | sort -u); do
  i=$((i + 1))
  one "$url" "$i" > "$tmp/repo.$i" &
done
wait
cat "$tmp"/repo.* | sort > "$tmp/repos"
[ -s "$tmp/repos" ] && mv "$tmp/repos" data/repos.tsv
# All repositories together, per month since the very first commit. Only when all of them were reached.
if [ ! -e "$tmp/missed" ]; then
  cat "$tmp"/months.* | sort | uniq -c | awk -v now="$(date -u +%Y-%m)" '
    { c[$2] = $1; if (!first) first = $2 }
    END { printf "%s\t", first; split(first, a, "-"); y = a[1] + 0; m = a[2] + 0
          for (;;) { k = sprintf("%04d-%02d", y, m); if (k > now) break; printf "%s%d", s, c[k]; s = ","; if (++m > 12) { m = 1; y++ } } print "" }' > data/months.txt
else echo "fetch: not every repository was reached, keeping the old total" >&2; fi
