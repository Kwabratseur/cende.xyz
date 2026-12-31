# cende.xyz

The personal website of Jeroen van 't Ende, mostly in C.

- `content/content.h`: all text in English, Dutch and Lithuanian, publications and projects. This is the file to edit.
- `src/site.c`: the static site generator. Packs styles, the font and the WebAssembly into one page per language:
  `/`, `/nl/` and `/lt/`.
- `src/wasm/scene.c`: the heat field, compiled to WebAssembly without a C library.
- `static/`: the drawing of the house (`house.svg`), styles, and the script that ties page and solver together.
- `static/logo.svg`, `static/icon.svg`: the logo, isotherms of the heat equation, computed by `tools/logo.py`.
- `data/`: the latest Mastodon posts, citation counts (OpenAlex) and the history of each repository, refreshed with `make data`.
- `files/`: documents to download, such as the thesis. They are copied to the site as they are.

The page is one simulation. The house, the ground, the night air and the name are cells in the same grid; walls insulate,
an opened wall leaks, headings give off heat as they scroll by, and the room you read about is heated by its thermostat.

## Build

Needs a C compiler, and clang with lld for WebAssembly.

```bash
make serve
```

`make data` needs curl, jq and git. When a visitor
scrolls to the Mastodon panel, the browser gets the newest posts and the replies straight from masto.nu. Replies of others are
never stored here.

## Contact form

A static page cannot send mail, so the form uses [Web3Forms](https://web3forms.com). Ask there for an access key with the
address that should receive the messages, and put the key in `CONTACT_KEY` in `content/content.h`. The key is meant to be
public; the address is not in the site. Without a key the form says that it is not connected.

## Put it online

The workflow *site* builds on every push. It publishes every night, and when you start it by hand (Actions, site, Run
workflow). The source in Settings, Pages has to be *GitHub Actions*.

The page has no absolute links, so a proxy in front is enough. Leave *Custom domain* empty, as for heatmind-site.
In the server block for `www.cende.xyz` in nginx (or *Custom Nginx Configuration* in Nginx Proxy Manager):

```nginx
location / {
    proxy_pass https://kwabratseur.github.io/cende.xyz/;
    proxy_http_version 1.1;
    proxy_ssl_server_name on;
    proxy_set_header Host kwabratseur.github.io;
    proxy_redirect https://kwabratseur.github.io/cende.xyz/ /;
    proxy_redirect http://kwabratseur.github.io/cende.xyz/ /;
}
```

The code has an MIT license; the font Figtree has the SIL Open Font License (`static/font/`), and the documents in `files/` are not
covered by either.
