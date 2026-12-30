#!/usr/bin/env bash
# Refreshes data/: the latest Mastodon posts and the activity of every repository
# in content/content.h. What cannot be reached keeps its previous value.
# Needs curl, jq and git. GITHUB_TOKEN is optional and only used to read stars.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT

id=$(sed -n 's/^#define MASTODON_ID *"\(.*\)"/\1/p' content/content.h)
host=$(sed -n 's/^#define MASTODON_HOST *"\(.*\)"/\1/p' content/content.h)
if curl -fsS -m 30 "https://$host/api/v1/accounts/$id/statuses?limit=20&exclude_replies=true&exclude_reblogs=true" |
  jq -r '[.[] | select(.visibility == "public" and .sensitive == false)][:5][] | [.created_at[:10], .url,
    (.content | gsub("<span class=\"invisible\">[^<]*</span>"; "") | gsub("</p>|<br ?/?>"; " ") | gsub("<[^>]+>"; "")
     | gsub("&#39;|&apos;"; "\u0027") | gsub("&quot;"; "\"") | gsub("&lt;"; "<") | gsub("&gt;"; ">") | gsub("&amp;"; "&")
     | gsub("\\s+"; " ") | sub("( ?#[^ ]+)+ ?$"; "")
     | if length > 280 then .[:280] | sub(" [^ ]*$"; "…") else . end)] | join("\t")' > "$tmp/posts" && [ -s "$tmp/posts" ]
then mv "$tmp/posts" data/posts.tsv; else echo "fetch: Mastodon not reached, keeping the old posts" >&2; fi

now=$(date +%s)
one() {                       # url -> url, commits, last commit, stars, commits per week for 52 weeks
  local url=$1 dir="$tmp/$(basename "$1")" stars=
  if ! git clone -q --bare --filter=tree:0 "$url" "$dir" 2>/dev/null; then grep -F "$url	" data/repos.tsv || true; return; fi
  stars=$(curl -fsS -m 20 ${GITHUB_TOKEN:+-H "Authorization: Bearer $GITHUB_TOKEN"} "${url/github.com/api.github.com/repos}" 2>/dev/null | jq -r '.stargazers_count // empty' || true)
  git -C "$dir" log --format='%ct' | awk -v now="$now" -v url="$url" -v stars="${stars:--1}" '
    { n++; if ($1 > last) last = $1; w = int((now - $1) / 604800); if (w >= 0 && w < 52) c[51 - w]++ }
    END { printf "%s\t%d\t%s\t%d\t", url, n, strftime("%Y-%m-%d", last, 1), stars; for (i = 0; i < 52; i++) printf "%s%d", i ? "," : "", c[i]; print "" }'
}
touch data/repos.tsv
i=0
for url in $(grep -oE '^ *"https://github.com/[^/"]+/[^/"]+"' content/content.h | tr -d ' "' | sort -u); do
  i=$((i + 1))
  one "$url" > "$tmp/repo.$i" &
done
wait
cat "$tmp"/repo.* | sort > "$tmp/repos"
[ -s "$tmp/repos" ] && mv "$tmp/repos" data/repos.tsv
