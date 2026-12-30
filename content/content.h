/* Everything the site says. Edit here, run `make`, done.
 * Text is plain UTF-8; the generator escapes it for HTML. */

#define ME_NAME  "Jeroen van 't Ende"
#define ME_MOTTO "Meten is weten, gissen is missen."

static const char *bio[] = {
  "I am a mechanical engineer who ended up in buildings, with a soft spot for software, electronics and anything that can be measured.",
  "Since 2017 I have worked at Saxion University of Applied Sciences, where I teach and do research in the Sustainable Building Technology group: how buildings really perform, measured on site and compared with the models. Next to that I run JvtEnde, my own engineering business.",
  "In 2016 my bachelor thesis was a model predictive controller for one office, on a Raspberry Pi. Ten years later the same idea heats whole houses, and is called HeatMind.",
};

/* Mastodon feed: the id is what https://<host>/api/v1/accounts/lookup?acct=<name> returns. */
#define MASTODON_HOST "masto.nu"
#define MASTODON_ID   "111866844136783223"
#define MASTODON_URL  "https://masto.nu/@kwabratseur"

/* Contact form: the access key of web3forms.com, made for the address that has to receive the
 * messages. It is meant to be public; the address itself is nowhere in the site. */
#define CONTACT_KEY   "269780bd-9d73-4399-86dd-dca8e0e52a83"

struct link { const char *name, *what, *url; };
static const struct link links[] = {
  {"GitHub",   "Kwabratseur",                          "https://github.com/Kwabratseur"},
  {"ORCID",    "0000-0002-7694-8485",                  "https://orcid.org/0000-0002-7694-8485"},
  {"Zenodo",   "moprecont, citable software",          "https://doi.org/10.5281/zenodo.25056046"},
  {"Saxion",   "Sustainable Building Technology",      "https://www.saxion.nl/onderzoek/onderzoekers/e/jeroen-van-t-ende"},
  {"LinkedIn", "jvtende",                              "https://www.linkedin.com/in/jvtende/"},
  {"Mastodon", "@kwabratseur@masto.nu",                "https://masto.nu/@kwabratseur"},
};

/* Publications, newest first. url may be "" when there is no working public copy. */
struct paper { int year; const char *title, *authors, *venue, *id, *url; };
static const struct paper papers[] = {
  {2026, "moprecont: model predictive control for building heating (grey-box RC model, nightly fit, 36 h optimiser)",
   "Kwabratseur", "Software, Zenodo", "10.5281/zenodo.25056046", "https://doi.org/10.5281/zenodo.25056046"},
  {2025, "Performance assessment of a ‘new skin’ deep renovation concept through in-situ measurements",
   "T.J.H. Rovers, C.W.J. Gieling, J.A.N. van 't Ende, G.A.M. Salemink, C. Struck",
   "International Retrofit Conference (IRC 2025), pp. 110–115", "PDF",
   "https://www.saxion.nl/binaries/content/assets/onderzoek/lectoraten/sustainable-building-technology/rovers-performance-assessment-of-a-new-skin-deep-renovation-concept-through-in-situ-measurements.pdf"},
  {2023, "Thermal characterization of a novel heated glass element",
   "T.J.H. Rovers, J.A.N. van 't Ende, C.W.J. Gieling, C. Struck, M. Ribberink",
   "Journal of Physics: Conference Series 2654, 012141", "10.1088/1742-6596/2654/1/012141", "https://doi.org/10.1088/1742-6596/2654/1/012141"},
  {2022, "Rotatable Smart TinyLab, a platform for testing integrated façades and indoor climate",
   "S. Mohammadi, A.M.S. Weersink, J.A.N. van 't Ende, C. Struck",
   "IOP Conference Series: Earth and Environmental Science 1085, 012055", "10.1088/1755-1315/1085/1/012055", "https://doi.org/10.1088/1755-1315/1085/1/012055"},
  {2022, "Towards the integration of air chemistry and building simulation models IAQ assessment",
   "J.A.N. van 't Ende, M. Lazaridis, C. Struck, A.M.S. Weersink",
   "CLIMA 2022", "10.34641/clima.2022.374", "https://doi.org/10.34641/clima.2022.374"},
  {2020, "Towards the evaluation of a thermal compartmentation renovation concept through in-situ measurements",
   "T.J.H. Rovers, C. Struck, J.A.N. van 't Ende",
   "E3S Web of Conferences 172, 01007 (NSB 2020)", "10.1051/e3sconf/202017201007", "https://doi.org/10.1051/e3sconf/202017201007"},
  {2019, "Quantifying the impact of renovation strategies: first experiences with thermal compartmentation",
   "T.J.H. Rovers, C. Struck, J.A.N. van 't Ende", "Saxion Research Conference 2019", "", ""},
  {2019, "In-situ prestatiebepaling van de gebouwschil; de co-heating test methode",
   "T.J.H. Rovers, C. Struck, J.A.N. van 't Ende, P.V.B. ten Berge", "Bouwfysica (in Dutch)", "", ""},
  {2016, "The application of thermal networks for the development of a Model Predictive Controller",
   "J.A.N. van 't Ende", "Bachelor thesis, University of Twente and Saxion", "PDF", "files/bachelor-thesis-mpc-2016.pdf"},
};

/* Rooms of the house, and the groups everywhere else. */
enum group { HOME, MEASURE, AIR, EARLIER, GROUPS };
static const char *group_name[GROUPS] = {
  "Home Assistant", "Measure, fit, trace", "Air, sun and simulation", "Earlier tinkering",
};

/* from/to: first and last commit, as a decimal year. */
struct project { enum group g; double from, to; const char *name, *line, *url, *more, *more_url; };
static const struct project projects[] = {
  {HOME, 2026.92, 2027.0, "HeatMind", "Model-predictive heating for Home Assistant. It learns how your house warms up and cools down, then plans 36 hours ahead against weather and price.",
   "https://github.com/Kwabratseur/HeatMind", "Site and game", "https://kwabratseur.github.io/heatmind-site/"},
  {HOME, 2026.93, 2027.0, "moprecont", "The engine underneath: a thermal RC network per room, fitted every night, with a Kalman filter and an optimiser. Pure Python and numpy.",
   "https://github.com/Kwabratseur/moprecont", "Cite it", "https://doi.org/10.5281/zenodo.25056046"},
  {HOME, 2026.92, 2027.0, "HeatMind Dashboard", "Lovelace cards and full pages for Home Assistant: every plan, price and heat flow, live.",
   "https://github.com/Kwabratseur/heatmind-dashboard", "", ""},
  {HOME, 2026.99, 2027.0, "HeatMind, the game", "Run a simulated house in eight chapters, supervised by a cat called Grumbles.",
   "https://github.com/Kwabratseur/heatmind-game", "Play", "https://kwabratseur.github.io/heatmind-site/play/"},
  {MEASURE, 2026.98, 2026.99, "ScopeDeck", "A clear front panel for the Rigol DS1054Z oscilloscope: deep memory, decoding, maths and guided test sequences.",
   "https://github.com/Kwabratseur/scopedeck", "", ""},
  {MEASURE, 2025.24, 2025.45, "Track & Trace", "Track building performance, and trace errors back to the source that caused them.",
   "https://github.com/Track-en-Trace/TracknTrace", "All repositories", "https://github.com/Track-en-Trace"},
  {MEASURE, 2023.02, 2026.97, "fimufit", "Fast iterative multi fitter. Write a model as plain equations, feed it measured time series, get the parameters back.",
   "https://github.com/Kwabratseur/fimufit", "", ""},
  {AIR, 2022.04, 2023.68, "Air Adverse Effect Index", "Master's thesis work. One index for how harmful a mix of trace gases is, applied to measurements and to every cell of an airflow simulation.",
   "https://github.com/Kwabratseur/AAEI", "On PyPI", "https://pypi.org/project/aaei/"},
  {AIR, 2022.27, 2022.27, "Surface Solar Load Statistics", "Solar load on any inclined surface, with statistical models tied to the location.",
   "https://github.com/Kwabratseur/Surface_Solar_Load_Statistics", "", ""},
  {AIR, 2022.26, 2022.3, "Smart TinyLab in ParaView", "Thermal airflow simulation of the TinyLab, with a full ParaView tutorial.",
   "https://github.com/Kwabratseur/STL-Thermal-Paraview-tutorial", "", ""},
  {EARLIER, 2020.83, 2022.27, "STOC", "Security through obscurity cryptography. Key exchange, a lot of XOR, and data hidden in pictures of cats.",
   "https://github.com/Kwabratseur/STOC", "", ""},
  {EARLIER, 2020.19, 2020.19, "Filefixer", "Patches a broken dependency at runtime, so you do not have to ship your own copy.",
   "https://github.com/Kwabratseur/Filefixer", "", ""},
  {EARLIER, 2016.5, 2017.01, "Screeps", "JavaScript that runs a colony on its own: farmers, truckers, builders and an army.",
   "https://github.com/Kwabratseur/screeps", "", ""},
  {EARLIER, 2014.56, 2014.56, "LED cube", "8 × 8 × 8 LEDs on an Arduino Due. The first repository.",
   "https://github.com/Kwabratseur/led-cube-due", "", ""},
};

/* The road to HeatMind. url may be "". */
struct step { const char *when, *what, *url; };
static const struct step steps[] = {
  {"2016", "Bachelor thesis: a model predictive controller for one office, with openHAB on a Raspberry Pi.", "files/bachelor-thesis-mpc-2016.pdf"},
  {"Before HeatMind", "An advanced thermal model of a house in Home Assistant, which I presented in the Netherlands.", ""},
  {"November 2026", "A home energy management system in three AppDaemon apps, which builds its own picture of the house.", "https://masto.nu/@kwabratseur/117688098452409671"},
  {"December 2026", "HeatMind: the same ideas as an integration anyone can install through HACS.", "https://masto.nu/@kwabratseur/117746899465290887"},
};

/* Cost of a typical winter day in one real house, in cents. Source: the Results page of the HeatMind wiki. */
struct day { const char *what; int cents; };
static const struct day days[] = {{"Gas boiler", 1587}, {"Heat pump", 975}, {"Heat pump with HeatMind", 833}};
#define DAYS_URL "https://github.com/Kwabratseur/HeatMind/wiki/Results"

/* The former jvtende.com, as kept by the Wayback Machine. */
#define OLD_SITE "https://web.archive.org/web/20220526110625/https://jvtende.com/"
