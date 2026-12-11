#define CLAY_IMPLEMENTATION
#include "clay.h"

double windowWidth = 1024, windowHeight = 768;
// Read by index.html to pick the HTML (0) or canvas (1) renderer. There's no
// switcher in the UI anymore, but the symbol is still exported from build.sh.
uint32_t ACTIVE_RENDERER_INDEX = 0;

// Font ids index into fontsById in index.html.
const uint32_t FONT_ID_SERIF = 0;
const uint32_t FONT_ID_SERIF_MEDIUM = 1;
const uint32_t FONT_ID_MONO = 2; // tech stacks only

// index.html multiplies every font size by GLOBAL_FONT_SCALING_FACTOR (0.8),
// so these are design pixels / 0.8. Every other measurement in this file is in
// design pixels, because text measurement comes back in CSS pixels.
#define FS_H1    35 // 28px
#define FS_H2    30 // 24px
#define FS_TITLE 21 // 17px
#define FS_BODY  19 // 15px
#define FS_META  18 // 14px
#define FS_MONO  16 // 13px
#define TRACKING 1  // px, on the desktop nav and tags

// The seasons, for the seasonal effect (see SEASON) and the colours (PALETTE).
typedef enum {
    SEASON_NONE = 0,
    SEASON_SPRING,
    SEASON_SUMMER,
    SEASON_AUTUMN,
    SEASON_WINTER,
    SEASON_COUNT
} Season;

// A slash from corner to corner, laid over the effects button while it is off:
// solid while the button is hovered or pressed, otherwise as faint as the emoji
// under it (110 / 255).
#define SLASH_IMAGE(colour, opacity) CLAY_STRING_CONST("data:image/svg+xml,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 44 44'><line x1='33' y1='11' x2='11' y2='33' stroke='%23" colour "' stroke-opacity='" opacity "' stroke-width='2' stroke-linecap='round'/></svg>")

// Semantic colour tokens, one set per season. Winter's teal and the greys come
// from yorushika.com. The other seasons keep the teal's OKLCH lightness at 1.5x
// its chroma with the hue turned, except summer, a dark night indigo with light
// text on it. Values marked "derived" are chosen here for contrast.
typedef struct {
    Clay_Color bg;
    Clay_Color white;       // nav links on hover, text in tags
    Clay_Color band;        // nav strip, chosen filter
    Clay_Color line;        // strong rules: under the nav, above the footer
    Clay_Color rule;        // hairlines between entries, thumbnail edges
    Clay_Color text;
    Clay_Color textMuted;   // dates, stacks
    Clay_Color accent;      // link hover
    Clay_Color navText;     // nav links at rest
    Clay_Color onBand;      // text on the band: the chosen filter
    Clay_Color tag;         // employer tags, under white text
    Clay_String slash;      // EffectsButton's slash, in a colour that shows on the band
    Clay_String slashFaded;
} Theme;

#define THEME_COMMON                                \
    .bg        = { 255, 255, 255, 255 }, /* #FFFFFF */ \
    .white     = { 255, 255, 255, 255 }, /* #FFFFFF */ \
    .line      = {  34,  34,  34, 255 }, /* #222222 */ \
    .rule      = { 221, 221, 221, 255 }, /* #DDDDDD */ \
    .text      = {  34,  34,  34, 255 }, /* #222222 */ \
    .textMuted = { 102, 102, 102, 255 }  /* #666666 derived */

// Light bands: dark text on them, and tags in the darker accent so white
// text reads on them. The solid slash only shows while the button is hovered,
// over the accent, so it is white like the tag text.
#define THEME_LIGHT_BAND                            \
    .navText    = { 34, 34, 34, 255 }, /* #222222 */ \
    .onBand     = { 34, 34, 34, 255 }, /* #222222 */ \
    .slash      = SLASH_IMAGE("FFFFFF", "1"),        \
    .slashFaded = SLASH_IMAGE("222222", "0.43")

static const Theme THEMES[SEASON_COUNT] = {
    [SEASON_SPRING] = { THEME_COMMON, THEME_LIGHT_BAND,
        .band   = { 231, 185, 202, 255 }, // #E7B9CA sakura
        .accent = { 152,  78, 109, 255 }, // #984E6D derived
        .tag    = { 152,  78, 109, 255 }, // #984E6D
    },
    [SEASON_SUMMER] = { THEME_COMMON,
        .band       = {  45,  59,  98, 255 }, // #2D3B62 night indigo
        .accent     = {  80, 102, 166, 255 }, // #5066A6 derived
        .tag        = {  45,  59,  98, 255 }, // #2D3B62: white already reads on the band
        .navText    = { 184, 193, 214, 255 }, // #B8C1D6 derived, brightening to white on hover
        .onBand     = { 255, 255, 255, 255 }, // #FFFFFF
        .slash      = SLASH_IMAGE("FFFFFF", "1"),
        .slashFaded = SLASH_IMAGE("FFFFFF", "0.43"),
    },
    [SEASON_AUTUMN] = { THEME_COMMON, THEME_LIGHT_BAND,
        .band   = { 230, 191, 165, 255 }, // #E6BFA5 maple
        .accent = { 151,  87,  38, 255 }, // #975726 derived
        .tag    = { 151,  87,  38, 255 }, // #975726
    },
    [SEASON_WINTER] = { THEME_COMMON, THEME_LIGHT_BAND,
        .band   = { 172, 208, 209, 255 }, // #ACD0D1 teal
        .accent = {  47, 118, 121, 255 }, // #2F7679 derived
        .tag    = {  47, 118, 121, 255 }, // #2F7679
    },
};

// index.html sets PALETTE to the season before the first frame, even for
// visitors who turned the effect off or asked their system to reduce motion.
uint32_t PALETTE = SEASON_WINTER;
#define T (&THEMES[PALETTE])

// Icons are images, so each season's hover colour (T->accent) needs its own
// file. index.html preloads the current season's.
typedef struct {
    Clay_String normal;
    Clay_String hover[SEASON_COUNT];
} Icon;

#define ICON(name) {                                                                   \
    CLAY_STRING_CONST("/clay/images/" name ".png"), {                                  \
        [SEASON_SPRING] = CLAY_STRING_CONST("/clay/images/" name "_hover_spring.png"), \
        [SEASON_SUMMER] = CLAY_STRING_CONST("/clay/images/" name "_hover_summer.png"), \
        [SEASON_AUTUMN] = CLAY_STRING_CONST("/clay/images/" name "_hover_autumn.png"), \
        [SEASON_WINTER] = CLAY_STRING_CONST("/clay/images/" name "_hover.png"),        \
    } }

static const Icon ICON_GITHUB   = ICON("github");
static const Icon ICON_LINKEDIN = ICON("linkedin");
static const Icon ICON_PAPER    = ICON("paper");

// -- Content --------------------------------------------------------------

typedef enum {
    LANG_ALL = 0,
    LANG_JAVA,
    LANG_JAVASCRIPT,
    LANG_PYTHON,
    LANG_CPP,
    LANG_C,
    LANG_TYPESCRIPT,
    LANG_RACKET,
    LANG_COUNT
} Lang;

static const Clay_String FILTER_LABELS[LANG_COUNT] = {
    CLAY_STRING_CONST("All"),
    CLAY_STRING_CONST("Java"),
    CLAY_STRING_CONST("JavaScript"),
    CLAY_STRING_CONST("Python"),
    CLAY_STRING_CONST("C++"),
    CLAY_STRING_CONST("C"),
    CLAY_STRING_CONST("TypeScript"),
    CLAY_STRING_CONST("Racket"),
};

// How many of the chips above actually render. Only "All" for now - there are
// too few projects for language filtering to earn the width it was taking.
// The enum, the labels and every project's .lang stay intact, so raising this
// to LANG_COUNT brings the language chips straight back as the list grows.
#define FILTERS_SHOWN 1

// Entry thumbnails have a fixed width; their height follows each image's own
// ratio, so nothing is cropped there. The home carousel fixes the height instead
// and lets each cell's width follow.
#define LOGO_WIDTH       180
#define LOGO_HEIGHT      64
#define HOME_LOGO_WIDTH  (mobileScreen ? 106 : 150)
#define HOME_LOGO_HEIGHT 60
#define THUMB_WIDTH  250
#define THUMB_ASPECT (16.0f / 10.0f)
#define CELL_HEIGHT  188
#define CELL_GAP     10
#define SKILL_CARD_WIDTH 260
#define SKILL_COPIES 3 // so the loop always has cards to show on both sides
#define PHOTO_GAP    5
// Spotify's two small players. Touch screens get the one without a track list,
// since the list scrolls by itself and a swipe that starts on it never moves the
// page. index.html sets TOUCH_SCREEN at startup.
uint32_t TOUCH_SCREEN = 0;
#define PLAYER_HEIGHT (mobileScreen || TOUCH_SCREEN ? 80 : 152)
#define BODY_LINE    25
#define BULLET_SIZE  6  // the dot in a bulleted description
#define BULLET_GUTTER 16 // the column the dot sits in, before the text

typedef struct {
    Clay_String year;
    Clay_String title;
    Clay_String desc;
    Clay_String stack;
    Clay_String url;
    Clay_String thumb;      // omit and the row renders without one
    float thumbAspect;      // width / height; 0 means 16:10
    float homeAspect;       // crop for the home carousel; 0 means uncropped
    bool thumbBorder;       // edge a white thumbnail on the Projects page
    uint32_t lang;
} Project;

static const Project PROJECTS[] = {
    {
        .year = CLAY_STRING_CONST("2026"),
        .title = CLAY_STRING_CONST("Paint & Guess Together"),
        .desc = CLAY_STRING_CONST("A real-time shared pixel canvas with a team drawing game on top, where Claude prepares a word for each round to draw and guess.\nEvery pixel travels over a hand-rolled binary WebSocket protocol, batched into 20 Hz ticks.\nServer processes stay in sync over Redis pub/sub, and every board can be rebuilt from an append-only event log."),
        .stack = CLAY_STRING_CONST("TypeScript \xc2\xb7 Node.js \xc2\xb7 WebSocket \xc2\xb7 Redis \xc2\xb7 SQLite \xc2\xb7 Claude API \xc2\xb7 Docker"),
        .url = CLAY_STRING_CONST("https://github.com/calvinKLyeung/pixel-canvas"),
        .thumb = CLAY_STRING_CONST("/clay/images/pixel_canvas.png"),
        .thumbAspect = 510.0f / 651.0f,
        .homeAspect = 1, // portrait screenshot; a square keeps the whole drawing
        .lang = LANG_TYPESCRIPT,
    },
    {
        .year = CLAY_STRING_CONST("2026"),
        .title = CLAY_STRING_CONST("Personal Webpage in C"),
        .desc = CLAY_STRING_CONST("This page: all content and layout written in C with Clay, compiled by Clang straight to WebAssembly.\nEvery frame, a JavaScript renderer adapted from Clay's example passes in the window size and pointer input, and Clay returns a fresh list of rectangles, text and images to draw."),
        .stack = CLAY_STRING_CONST("c \xc2\xb7 clay \xc2\xb7 wasm"),
        .url = CLAY_STRING_CONST("https://github.com/calvinKLyeung/calvinKLyeung.github.io"),
        .thumb = CLAY_STRING_CONST("/clay/images/self_in_c.svg"),
        .thumbBorder = true,
        .lang = LANG_C,
    },
    {
        .year = CLAY_STRING_CONST("2026"),
        .title = CLAY_STRING_CONST("Christmas Tree Studio"),
        .desc = CLAY_STRING_CONST("A programmable 3D Christmas tree whose lights you drive by writing Python in the browser.\nThree.js renders the scene; Pyodide runs the interpreter client-side.\nShips with 300 programmable lights, preset animations and demo scripts to start from."),
        .stack = CLAY_STRING_CONST("TypeScript \xc2\xb7 Three.js \xc2\xb7 Python \xc2\xb7 Pyodide"),
        .url = CLAY_STRING_CONST("https://github.com/calvinKLyeung/christmas-tree-studio"),
        .thumb = CLAY_STRING_CONST("/clay/images/Christmas_Tree_Studio.png"),
        .lang = LANG_TYPESCRIPT,
    },
    {
        .year = CLAY_STRING_CONST("2025"),
        .title = CLAY_STRING_CONST("Racket-ish Compiler"),
        .desc = CLAY_STRING_CONST("A nanopass compiler translating a subset of Racket to x86-64, with higher-order functions, lexical scoping, macros and dynamic type checking.\nGraph-coloring register allocation and redundancy elimination cut generated code 83%, from 120K to 20K lines, and ran 10x faster."),
        .stack = CLAY_STRING_CONST("Racket \xc2\xb7 x86-64 \xc2\xb7 RackUnit"),
        .thumb = CLAY_STRING_CONST("/clay/images/racket_compiler.svg"),
        // no .url — closed source, so no repo link
        .lang = LANG_RACKET,
    },
    {
        .year = CLAY_STRING_CONST("2024"),
        .title = CLAY_STRING_CONST("Course Planning Application"),
        .desc = CLAY_STRING_CONST("A multi-semester planner for optimizing course schedules and tracking degree progress.\nSwing interface for interaction, JSON files for persistence.\nCourses are tracked by term with completion status and grades, and credit totals roll up across the plan."),
        .stack = CLAY_STRING_CONST("Java \xc2\xb7 Swing \xc2\xb7 JUnit"),
        .url = CLAY_STRING_CONST("https://github.com/calvinKLyeung/CoursePlanningApp"),
        .thumb = CLAY_STRING_CONST("/clay/images/Course_Plan_App.png"),
        .thumbAspect = 320.0f / 240.0f,
        .lang = LANG_JAVA,
    },
    {
        .year = CLAY_STRING_CONST("2024"),
        .title = CLAY_STRING_CONST("HackMatch (nwPlus HackCamp 2024)"),
        .desc = CLAY_STRING_CONST("A hackathon front end pairing engineers with complementary collaborators.\nInteractive UI that filters and matches on technical expertise.\nProfiles surface each developer's recent GitHub activity through the GitHub API."),
        .stack = CLAY_STRING_CONST("JavaScript \xc2\xb7 HTML \xc2\xb7 CSS"),
        .url = CLAY_STRING_CONST("https://devpost.com/software/hackmatch-v3tlq8"),
        .thumb = CLAY_STRING_CONST("/clay/images/Hack_Match.png"),
        .thumbAspect = 356.0f / 200.0f,
        .lang = LANG_JAVASCRIPT,
    },
    {
        .year = CLAY_STRING_CONST("2023"),
        .title = CLAY_STRING_CONST("Mini B+ Tree Database"),
        .desc = CLAY_STRING_CONST("A small runtime database exposing CRUD over a hand-rolled B+ tree.\nO(log n) lookups and fast range scans under a tight memory budget.\nNodes are managed with raw pointers rather than smart pointers, as deliberate practice in manual memory management."),
        .stack = CLAY_STRING_CONST("C++ \xc2\xb7 GoogleTest"),
        .url = CLAY_STRING_CONST("https://github.com/calvinKLyeung/BPlusTreeDBMS"),
        .thumb = CLAY_STRING_CONST("/clay/images/bplus_tree.svg"),
        .lang = LANG_CPP,
    },
    {
        .year = CLAY_STRING_CONST("2023"),
        .title = CLAY_STRING_CONST("RSA Algorithm Exploration"),
        .desc = CLAY_STRING_CONST("RSA implemented from scratch \xe2\x80\x94 prime generation, modular exponentiation and key management.\nBenchmarked for security and speed across key sizes.\nSmall keys and per-character encryption leave it breakable, shown by factoring n with Pollard's rho and by a cipher-to-glyph lookup that never needs the private key."),
        .stack = CLAY_STRING_CONST("Python \xc2\xb7 Jupyter Notebook"),
        .url = CLAY_STRING_CONST("https://github.com/calvinKLyeung/RSA-Algo-Exploration"),
        .thumb = CLAY_STRING_CONST("/clay/images/rsa.svg"),
        .lang = LANG_PYTHON,
    },
};
#define PROJECT_COUNT (sizeof(PROJECTS) / sizeof(PROJECTS[0]))

typedef struct {
    Clay_String period;
    Clay_String role;
    Clay_String desc;
    Clay_String home;       // the one line shown on the home page
    Clay_String homeRole;   // optional: shorter forms of .role and .period
    Clay_String homePeriod; // for the home page
    Clay_String org;        // optional: the employer, in a teal tag under the title
    Clay_String note;       // beside the tag: the team, or where the school is
    Clay_String url;        // optional: a paper, posting, or write-up
    Clay_String logo;       // omit and the row renders without one
    float logoAspect; // width / height of the artwork
} Experience;

static const Experience EXPERIENCE[] = {
    {
        .period = CLAY_STRING_CONST("May 2026 \xe2\x80\x93 Dec 2026"),
        .role = CLAY_STRING_CONST("Software Developer in Test, Co-op"),
        .desc = CLAY_STRING_CONST("Maintained 2,220+ Java and Selenium regression tests.\nAutomated 100+ new integration and end-to-end tests across GraphQL queries, UI flows and AWS S3, OneDrive and Google Drive storage \xe2\x80\x94 saving 8 hours of manual testing per sprint.\nStabilized flaky tests in GitLab CI to hold a 99.7% average pass rate and catch defects ahead of staging and production releases.\nRefactored the framework around the Page Object Model.\nWorked with developers to trace and document defects in Jira and Qase."),
        .home = CLAY_STRING_CONST("Looked after 2,220+ automated tests and talked the flaky ones into behaving."),
        .org = CLAY_STRING_CONST("Jostle"),
        .note = CLAY_STRING_CONST("QA Automation"),
        .logo = CLAY_STRING_CONST("/clay/images/jostle.png"),
        .logoAspect = 288.0f / 74.0f,
    },
    {
        .period = CLAY_STRING_CONST("Dec 2019 \xe2\x80\x93 Jul 2023"),
        .role = CLAY_STRING_CONST("Research Assistant"),
        .desc = CLAY_STRING_CONST("Built Python tooling that extracts text and images from historical newspapers using BERT and YOLO.\nAutomated quality checks for fold marks, color accuracy and other scanning defects that improved digitization throughput 200%.\nCo-authored an IEEE PRAI 2023 paper on assembling photo albums from historical newspapers with computer vision."),
        .home = CLAY_STRING_CONST("Taught Python to read old newspapers, and to complain about the fold marks."),
        .org = CLAY_STRING_CONST("The Chinese University of Hong Kong Library"),
        .note = CLAY_STRING_CONST("Digital Initiatives"),
        .url = CLAY_STRING_CONST("https://doi.org/10.1109/PRAI59366.2023.10332028"),
        .logo = CLAY_STRING_CONST("/clay/images/cuhk.png"),
        .logoAspect = 758.0f / 193.0f,
    },
};
#define EXPERIENCE_COUNT (sizeof(EXPERIENCE) / sizeof(EXPERIENCE[0]))

// Same shape as a job: .role is the school, .note its location.
static const Experience EDUCATION[] = {
    {
        .period = CLAY_STRING_CONST("Sep 2024 \xe2\x80\x93 May 2028 (expected)"),
        .role = CLAY_STRING_CONST("University of British Columbia"),
        .desc = CLAY_STRING_CONST("Bachelor of Computer Science, Co-op program."),
        .home = CLAY_STRING_CONST("Fiddling with systems and lambdas."),
        .homeRole = CLAY_STRING_CONST("UBC"),
        .homePeriod = CLAY_STRING_CONST("Ongoing since 2024"),
        .note = CLAY_STRING_CONST("Vancouver, BC"),
        .logo = CLAY_STRING_CONST("/clay/images/ubc.png"),
        .logoAspect = 720.0f / 160.0f,
    },
    {
        .period = CLAY_STRING_CONST("Sep 2016 \xe2\x80\x93 Jul 2019"),
        .role = CLAY_STRING_CONST("City University of Hong Kong"),
        .desc = CLAY_STRING_CONST("Bachelor of Social Sciences in Public Policy and Politics, Minor in Japanese Studies."),
        .home = CLAY_STRING_CONST("Read papers on policy and politics, and picked up Japanese."),
        .homeRole = CLAY_STRING_CONST("CityU HK"),
        .homePeriod = CLAY_STRING_CONST("Done"),
        .note = CLAY_STRING_CONST("Hong Kong"),
        .logo = CLAY_STRING_CONST("/clay/images/cityu.png"),
        .logoAspect = 480.0f / 271.0f,
    },
};
#define EDUCATION_COUNT (sizeof(EDUCATION) / sizeof(EDUCATION[0]))

#define SKILLS_PER_GROUP 10 // most in any one group
#define SKILL_COLUMNS 2

typedef struct {
    Clay_String group;
    struct { Clay_String name; Clay_String logo; } skills[SKILLS_PER_GROUP];
} SkillGroup;

static const SkillGroup SKILLS[] = {
    { CLAY_STRING_CONST("Languages"), {
        { CLAY_STRING_CONST("Java"), CLAY_STRING_CONST("/clay/images/skills/java.png") },
        { CLAY_STRING_CONST("TypeScript"), CLAY_STRING_CONST("/clay/images/skills/typescript.png") },
        { CLAY_STRING_CONST("JavaScript"), CLAY_STRING_CONST("/clay/images/skills/javascript.png") },
        { CLAY_STRING_CONST("Python"), CLAY_STRING_CONST("/clay/images/skills/python.png") },
        { CLAY_STRING_CONST("C"), CLAY_STRING_CONST("/clay/images/skills/c.png") },
        { CLAY_STRING_CONST("C++"), CLAY_STRING_CONST("/clay/images/skills/cplusplus.png") },
        { CLAY_STRING_CONST("SQL"), CLAY_STRING_CONST("/clay/images/skills/sql.png") },
        { CLAY_STRING_CONST("CUDA"), CLAY_STRING_CONST("/clay/images/skills/nvidia.png") },
        { CLAY_STRING_CONST("Racket"), CLAY_STRING_CONST("/clay/images/skills/racket.png") },
        { CLAY_STRING_CONST("x86-64"), CLAY_STRING_CONST("/clay/images/skills/x86.png") },
    } },
    { CLAY_STRING_CONST("Backend"), {
        { CLAY_STRING_CONST("Node.js"), CLAY_STRING_CONST("/clay/images/skills/nodejs.png") },
        { CLAY_STRING_CONST("Fastify"), CLAY_STRING_CONST("/clay/images/skills/fastify.png") },
        { CLAY_STRING_CONST("Spring"), CLAY_STRING_CONST("/clay/images/skills/spring.png") },
        { CLAY_STRING_CONST("GraphQL"), CLAY_STRING_CONST("/clay/images/skills/graphql.png") },
        { CLAY_STRING_CONST("WebSockets"), CLAY_STRING_CONST("/clay/images/skills/websockets.png") },
        { CLAY_STRING_CONST("Redis"), CLAY_STRING_CONST("/clay/images/skills/redis.png") },
        { CLAY_STRING_CONST("MySQL"), CLAY_STRING_CONST("/clay/images/skills/mysql.png") },
        { CLAY_STRING_CONST("SQLite"), CLAY_STRING_CONST("/clay/images/skills/sqlite.png") },
    } },
    { CLAY_STRING_CONST("Tools"), {
        { CLAY_STRING_CONST("Git"), CLAY_STRING_CONST("/clay/images/skills/git.png") },
        { CLAY_STRING_CONST("GitLab CI"), CLAY_STRING_CONST("/clay/images/skills/gitlab.png") },
        { CLAY_STRING_CONST("Docker"), CLAY_STRING_CONST("/clay/images/skills/docker.png") },
        { CLAY_STRING_CONST("AWS"), CLAY_STRING_CONST("/clay/images/skills/amazonwebservices.png") },
        { CLAY_STRING_CONST("Linux"), CLAY_STRING_CONST("/clay/images/skills/linux.png") },
        { CLAY_STRING_CONST("Shell"), CLAY_STRING_CONST("/clay/images/skills/bash.png") },
    } },
    { CLAY_STRING_CONST("Testing"), {
        { CLAY_STRING_CONST("Selenium"), CLAY_STRING_CONST("/clay/images/skills/selenium.png") },
        { CLAY_STRING_CONST("JUnit"), CLAY_STRING_CONST("/clay/images/skills/junit.png") },
        { CLAY_STRING_CONST("GoogleTest"), CLAY_STRING_CONST("/clay/images/skills/googletest.png") },
        { CLAY_STRING_CONST("RackUnit"), CLAY_STRING_CONST("/clay/images/skills/racket.png") },
        { CLAY_STRING_CONST("Chai"), CLAY_STRING_CONST("/clay/images/skills/chai.png") },
    } },
};
#define SKILLS_COUNT (sizeof(SKILLS) / sizeof(SKILLS[0]))

// Extras show under an interest on its tab, not on the home page. Any can be
// left out. To add some:
//     .links  = { { CLAY_STRING_CONST("label"), CLAY_STRING_CONST("https://...") } },
//     .photos = { { CLAY_STRING_CONST("/clay/images/x.jpg"), 3.0f / 2.0f } }, // width / height
//     .spotify = { CLAY_STRING_CONST("https://open.spotify.com/embed/album/<id>") }, // or embed/playlist/<id>
//     .videos = { CLAY_STRING_CONST("https://www.youtube-nocookie.com/embed/<id>") },
#define INTEREST_EXTRAS 6 // most of each, per interest
#define INTEREST_GUTTER 34 // the icon and the gap after it

typedef struct {
    Clay_String icon;   // optional; the text column stays aligned either way
    Clay_String text;
    struct { Clay_String label; Clay_String url; } links[INTEREST_EXTRAS];
    struct { Clay_String src; float aspect; } photos[INTEREST_EXTRAS];
    Clay_String spotify[INTEREST_EXTRAS]; // the /embed/ form of the address
    Clay_String videos[INTEREST_EXTRAS];  // likewise
} Interest;

static const Interest INTERESTS[] = {
    { .icon = CLAY_STRING_CONST("\xf0\x9f\x93\xb7"),
      .text = CLAY_STRING_CONST("Walking around town with a camera \xe2\x80\x94 mostly Hong Kong, Japan, and Canada."),
      .photos = {
          { CLAY_STRING_CONST("/clay/images/photo_crow.jpg"), 768.0f / 1024.0f },
          { CLAY_STRING_CONST("/clay/images/photo_fog.jpg"), 1024.0f / 768.0f },
          { CLAY_STRING_CONST("/clay/images/photo_statue.jpg"), 1961.0f / 1300.0f },
          { CLAY_STRING_CONST("/clay/images/photo_torii.jpg"), 975.0f / 1300.0f },
      } },
    { .icon = CLAY_STRING_CONST("\xf0\x9f\x8e\xb5"),
      .text = CLAY_STRING_CONST("Music with no discernible pattern: Cantopop, J-pop, English pop, classical, jazz, musicals, film scores."),
      .spotify = {
          CLAY_STRING_CONST("https://open.spotify.com/embed/album/4gsij82NzREEwKhC0dTvHE"), // strobo, Vaundy
          CLAY_STRING_CONST("https://open.spotify.com/embed/playlist/37i9dQZF1DZ06evO1Dy2vS"), // This Is Eason Chan, Spotify
          CLAY_STRING_CONST("https://open.spotify.com/embed/album/2G4AUqfwxcV1UdQjm2ouYr"), // Ghost Stories, Coldplay
          CLAY_STRING_CONST("https://open.spotify.com/embed/album/561qUZZO6f2sILHUMlXmlM"), // A Symphonic Celebration, Joe Hisaishi
          CLAY_STRING_CONST("https://open.spotify.com/embed/album/1LvZUmULkYj2c3oxIZhbkX"), // Island Songs, Olafur Arnalds
          CLAY_STRING_CONST("https://open.spotify.com/embed/album/1XoE7ZirQ3gjxq8HIzTJU9"), // Cowboy Bebop (Original Motion Picture Soundtrack), Seatbelts
      } },
    { .icon = CLAY_STRING_CONST("\xf0\x9f\x8e\xac"),
      .text = CLAY_STRING_CONST("Anime and film \xe2\x80\x94 lately Frieren, Perfect Days, Chungking Express."),
      // Official trailers, from the distributors' own channels.
      .videos = {
          CLAY_STRING_CONST("https://www.youtube-nocookie.com/embed/Iv8YO5BXCAQ"), // Perfect Days, MUBI
          CLAY_STRING_CONST("https://www.youtube-nocookie.com/embed/OPCug9jyG9k"), // Chungking Express 4K, Block 2
      } },
    { .icon = CLAY_STRING_CONST("\xf0\x9f\x8e\xae"),
      .text = CLAY_STRING_CONST("Games, lighter than they used to be: years of Apex and Monster Hunter, now Pokémon Champions."),
      // Ranked result, cropped to leave out the player name and trainer ID.
      .photos = { { CLAY_STRING_CONST("/clay/images/game_pokemon.jpg"), 2212.0f / 1096.0f } } },
};
#define INTERESTS_COUNT (sizeof(INTERESTS) / sizeof(INTERESTS[0]))

// -- Frame arena ----------------------------------------------------------

typedef struct {
    void* memory;
    uintptr_t offset;
} Arena;

Arena frameArena = {};

typedef struct d {
    Clay_String link;
    bool cursorPointer;
    bool disablePointerEvents;
} CustomHTMLData;

CustomHTMLData* FrameAllocateCustomData(CustomHTMLData data) {
    CustomHTMLData *customData = (CustomHTMLData *)(frameArena.memory + frameArena.offset);
    *customData = data;
    frameArena.offset += sizeof(CustomHTMLData);
    return customData;
}

Clay_String* FrameAllocateString(Clay_String string) {
    Clay_String *allocated = (Clay_String *)(frameArena.memory + frameArena.offset);
    *allocated = string;
    frameArena.offset += sizeof(Clay_String);
    return allocated;
}

// -- Interaction ----------------------------------------------------------

uint32_t ACTIVE_FILTER = LANG_ALL;

typedef enum {
    SECTION_HOME = 0,
    SECTION_PROJECTS,
    SECTION_EXPERIENCE,
    SECTION_EDUCATION,
    SECTION_INTERESTS,
    SECTION_COUNT
} Section;

static const Clay_String SECTION_LABELS[SECTION_COUNT] = {
    CLAY_STRING_CONST("Home"),
    CLAY_STRING_CONST("Projects"),
    CLAY_STRING_CONST("Experience"),
    CLAY_STRING_CONST("Education"),
    CLAY_STRING_CONST("Interests"),
};

uint32_t ACTIVE_SECTION = SECTION_HOME;
// Switching pages while scrolled down would otherwise strand you mid-section.
bool resetScrollNextFrame = false;

// The sideways-scrolling rows on the home page, by element id.
enum { CAROUSEL_PROJECTS = 0, CAROUSEL_SKILLS };
static const Clay_String CAROUSELS[] = {
    CLAY_STRING_CONST("HomeCarousel"),
    CLAY_STRING_CONST("SkillCarousel"),
};

// Which carousel should move, and the scroll position to move it to; -1 is
// none. index.html reads these after each frame, scrolls the element and resets
// the position, since the browser owns the scroll offset. A position, not a
// distance, because the row may move on before index.html gets to it.
uint32_t CAROUSEL_TARGET = 0;
int32_t CAROUSEL_TO = -1;

// The carousel index.html keeps drifting in a loop: its element id, 0 when it is
// not on screen, and the width of one copy of its contents.
uint32_t LOOP_TARGET = 0;
int32_t LOOP_PERIOD = 0;

// Where each row was last sent, so presses during a slide count from there and
// not from wherever the row happens to be part-way through; and where it is now.
float carouselHeading[2] = { -1, -1 };
float carouselAt[2] = {};

void HandleCarouselButton(Clay_ElementId elementId, Clay_PointerData pointerInfo, void *userData) {
    if (pointerInfo.state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME) {
        uint32_t carousel = elementId.offset / 2;
        carouselHeading[carousel] = carouselAt[carousel] + (int32_t)userData;
        CAROUSEL_TARGET = Clay_GetElementId(CAROUSELS[carousel]).id; // two buttons each
        CAROUSEL_TO = (int32_t)(carouselHeading[carousel] + 0.5f);
    }
}

void HandleFilterButton(Clay_ElementId elementId, Clay_PointerData pointerInfo, void *userData) {
    if (pointerInfo.state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME) {
        ACTIVE_FILTER = (uint32_t)userData;
    }
}

// Where index.html should scroll to when the page changes. Opening a project
// from the home page sets targetProject, and the row's position is filled in
// once the Projects page has been laid out.
int32_t SCROLL_TO = 0;
int32_t targetProject = -1;

// The enlarged photo, as 1 + its index across all interests; 0 is closed.
// index.html also clears this when Escape is pressed.
uint32_t LIGHTBOX = 0;

void HandlePhoto(Clay_ElementId elementId, Clay_PointerData pointerInfo, void *userData) {
    if (pointerInfo.state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME) {
        LIGHTBOX = (uint32_t)userData;
    }
}

// Set when the footer link is pressed; index.html scrolls up and clears it.
uint32_t BACK_TO_TOP = 0;

void HandleBackToTop(Clay_ElementId elementId, Clay_PointerData pointerInfo, void *userData) {
    if (pointerInfo.state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME) {
        BACK_TO_TOP = 1;
    }
}

// The seasonal effect over the page (snow and so on), which index.html draws.
// index.html sets SEASON once it has picked one, leaving it SEASON_NONE when
// there is none (the visitor asked their system to reduce motion), and sets
// EFFECTS_ON from the visitor's last choice. EffectsButton flips EFFECTS_ON
// and index.html starts or stops the effect to match.
static const Clay_String SEASON_ICONS[SEASON_COUNT] = {
    CLAY_STRING_CONST(""),
    CLAY_STRING_CONST("🌸"),
    CLAY_STRING_CONST("🎆"),
    CLAY_STRING_CONST("🍁"),
    CLAY_STRING_CONST("❄️"),
};

uint32_t SEASON = SEASON_NONE;
uint32_t EFFECTS_ON = 1;
#define EFFECTS_BUTTON_SIZE   40 // a comfortable size to tap
#define EFFECTS_BUTTON_MARGIN 20 // from the window's bottom-right corner
#define EFFECTS_ICON_SIZE     28 // 22px: the emoji fills about half the button
#define EFFECTS_ICON_LIFT     4

void HandleEffectsToggle(Clay_ElementId elementId, Clay_PointerData pointerInfo, void *userData) {
    if (pointerInfo.state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME) {
        EFFECTS_ON = !EFFECTS_ON;
    }
}

void HandleProjectLink(Clay_ElementId elementId, Clay_PointerData pointerInfo, void *userData) {
    if (pointerInfo.state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME) {
        ACTIVE_SECTION = SECTION_PROJECTS;
        ACTIVE_FILTER = LANG_ALL; // so the row is sure to be there
        targetProject = (int32_t)userData;
    }
}

void HandleSectionLink(Clay_ElementId elementId, Clay_PointerData pointerInfo, void *userData) {
    if (pointerInfo.state == CLAY_POINTER_DATA_PRESSED_THIS_FRAME && ACTIVE_SECTION != (uint32_t)userData) {
        ACTIVE_SECTION = (uint32_t)userData;
        SCROLL_TO = 0;
        resetScrollNextFrame = true;
    }
}

// -- Components -----------------------------------------------------------

// Text that carries no pointer events, so hovering a parent still registers.
#define PASSTHROUGH FrameAllocateCustomData((CustomHTMLData) { .disablePointerEvents = true })

// How far each nav link is into its hover, 0 to 1, and the seconds it takes.
float navHover[SECTION_COUNT] = {};
float frameSeconds = 0;
#define NAV_HOVER_TIME 0.3f

// After yorushika.com's menu: the text (dark, or pale on summer's dark band)
// turns white on hover while a white underline slides in from the left, then
// out to the right. The current page stays as it was at rest, which also covers
// phones, where hover sticks after a tap.
void NavLink(uint32_t section, bool mobileScreen) {
    bool active = ACTIVE_SECTION == section;
    CLAY(CLAY_IDI("NavLink", section), {
        .layout = { .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 1 },
        .backgroundColor = T->band,
        .userData = FrameAllocateCustomData((CustomHTMLData) { .cursorPointer = true }),
    }) {
        bool entering = Clay_Hovered() && !active;
        Clay_OnHover(HandleSectionLink, (void *)section);
        float t = navHover[section] + (entering ? frameSeconds : -frameSeconds) / NAV_HOVER_TIME;
        t = active || t < 0 ? 0 : (t > 1 ? 1 : t);
        navHover[section] = t;
        CLAY_TEXT(SECTION_LABELS[section], CLAY_TEXT_CONFIG({
            .fontSize = mobileScreen ? FS_MONO : FS_META, .fontId = FONT_ID_SERIF_MEDIUM, .letterSpacing = mobileScreen ? 0 : TRACKING,
            .textColor = {
                T->navText.r + (T->white.r - T->navText.r) * t,
                T->navText.g + (T->white.g - T->navText.g) * t,
                T->navText.b + (T->white.b - T->navText.b) * t, 255 },
            .userData = PASSTHROUGH }));
        CLAY(CLAY_IDI("NavUnderlineRow", section), { .layout = {
            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(1) },
            .childAlignment = { .x = entering ? CLAY_ALIGN_X_LEFT : CLAY_ALIGN_X_RIGHT },
        } }) {
            if (active || t > 0) {
                CLAY(CLAY_IDI("NavUnderline", section), {
                    .layout = { .sizing = { CLAY_SIZING_PERCENT(active ? 1 : t), CLAY_SIZING_FIXED(1) } },
                    .backgroundColor = active ? T->navText : T->white,
                }) {}
            }
        }
    }
}

// Full-width strip. Phones get smaller, tighter links so all five fit at 320px.
void NavBar(bool mobileScreen) {
    CLAY(CLAY_ID("Nav"), {
        .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .childGap = mobileScreen ? (windowWidth < 360 ? 6 : 12) : 24, .childAlignment = { .x = CLAY_ALIGN_X_CENTER }, .padding = { 8, 8, 12, 12 } },
        .backgroundColor = T->band,
        .border = { .width = { .bottom = 1 }, .color = T->line },
    }) {
        for (uint32_t section = 0; section < SECTION_COUNT; section++) {
            NavLink(section, mobileScreen);
        }
    }
}

// A link with an optional icon, underlined in the text colour.
void IconLink(Clay_ElementId id, Clay_String label, Icon icon, Clay_String url) {
    CLAY(id, {
        .layout = { .childGap = 6, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }, .padding = { 0, 0, 0, 1 } },
        .backgroundColor = T->bg,
        .border = { .width = { .bottom = 1 }, .color = Clay_Hovered() ? T->accent : T->text },
        .userData = FrameAllocateCustomData((CustomHTMLData) { .link = url, .cursorPointer = true }),
    }) {
        bool hovered = Clay_Hovered();
        if (icon.normal.length > 0) {
            CLAY_AUTO_ID({
                .layout = { .sizing = { CLAY_SIZING_FIXED(14) } },
                .aspectRatio = { 1 },
                .image = { .imageData = FrameAllocateString(hovered ? icon.hover[PALETTE] : icon.normal) },
            }) {}
        }
        CLAY_TEXT(label, CLAY_TEXT_CONFIG({
            .fontSize = FS_BODY, .fontId = FONT_ID_SERIF,
            .textColor = hovered ? T->accent : T->text,
            .userData = PASSTHROUGH }));
    }
}

// Filled with the nav strip's colour when chosen or hovered, like the menu.
// The text there is T->onBand: dark, since white on the light bands is faint,
// but white on summer's dark one.
void FilterButton(uint32_t lang) {
    bool active = ACTIVE_FILTER == lang;
    CLAY(CLAY_IDI("FilterButton", lang), {
        .layout = { .padding = { 8, 8, 3, 3 } },
        .backgroundColor = active || Clay_Hovered() ? T->band : T->bg,
        .border = { .width = { 1, 1, 1, 1 }, .color = active || Clay_Hovered() ? T->band : T->text },
        .userData = FrameAllocateCustomData((CustomHTMLData) { .cursorPointer = true }),
    }) {
        bool filled = active || Clay_Hovered();
        Clay_OnHover(HandleFilterButton, (void *)lang);
        CLAY_TEXT(FILTER_LABELS[lang], CLAY_TEXT_CONFIG({
            .fontSize = FS_BODY, .fontId = FONT_ID_SERIF, .textColor = filled ? T->onBand : T->text, .userData = PASSTHROUGH }));
    }
}

void PageTitle(Clay_String title) {
    CLAY_TEXT(title, CLAY_TEXT_CONFIG({ .fontSize = FS_H1, .fontId = FONT_ID_SERIF_MEDIUM, .textColor = T->text }));
}

// Title with its date trailing in grey; stacked on mobile, where the longer
// periods would not fit beside it.
void TitleAndDate(bool mobileScreen, Clay_String title, Clay_String date) {
    CLAY_AUTO_ID({ .layout = {
        .layoutDirection = mobileScreen ? CLAY_TOP_TO_BOTTOM : CLAY_LEFT_TO_RIGHT,
        .childGap = mobileScreen ? 2 : 8,
        .childAlignment = { .y = mobileScreen ? CLAY_ALIGN_Y_TOP : CLAY_ALIGN_Y_BOTTOM },
    } }) {
        CLAY_TEXT(title, CLAY_TEXT_CONFIG({ .fontSize = FS_TITLE, .fontId = FONT_ID_SERIF_MEDIUM, .textColor = T->text }));
        CLAY_AUTO_ID({ .layout = { .padding = { 0, 0, 0, mobileScreen ? 0 : 2 } } }) {
            CLAY_TEXT(date, CLAY_TEXT_CONFIG({ .fontSize = FS_META, .fontId = FONT_ID_SERIF, .textColor = T->textMuted }));
        }
    }
}

// Fitted inside one box, so wide wordmarks and squarer marks carry similar
// weight. With column set, the box keeps its full width and narrower logos
// centre in it, which lines them up from row to row.
void Logo(Clay_ElementId id, Clay_String logo, float aspect, float maxWidth, float maxHeight, bool column) {
    float width = maxHeight * aspect;
    if (width > maxWidth) { width = maxWidth; }
    CLAY_AUTO_ID({ .layout = {
        .sizing = { column ? CLAY_SIZING_FIXED(maxWidth) : CLAY_SIZING_FIT(0) },
        .childAlignment = { .x = CLAY_ALIGN_X_CENTER },
    } }) {
        CLAY(id, {
            .layout = { .sizing = { CLAY_SIZING_FIXED(width) } },
            .aspectRatio = { aspect },
            .image = { .imageData = FrameAllocateString(logo) },
        }) {}
    }
}

// The employer in a square tag, after the category tags on yorushika.com: white
// text on the season's darker accent, which it is readable on.
// No tracking on phones, so the longest name stays on one line.
void OrgLine(bool mobileScreen, Clay_String org, Clay_String note) {
    CLAY_AUTO_ID({ .layout = {
        .layoutDirection = mobileScreen ? CLAY_TOP_TO_BOTTOM : CLAY_LEFT_TO_RIGHT,
        .childGap = mobileScreen ? 6 : 10,
        .childAlignment = { .y = mobileScreen ? CLAY_ALIGN_Y_TOP : CLAY_ALIGN_Y_CENTER },
    } }) {
        if (org.length > 0) {
            CLAY_AUTO_ID({ .layout = { .padding = { 8, 7, 2, 3 } }, .backgroundColor = T->tag }) {
                CLAY_TEXT(org, CLAY_TEXT_CONFIG({ .fontSize = FS_MONO, .fontId = FONT_ID_SERIF_MEDIUM, .letterSpacing = mobileScreen ? 0 : TRACKING, .textColor = T->white }));
            }
        }
        if (note.length > 0) {
            CLAY_TEXT(note, CLAY_TEXT_CONFIG({ .fontSize = FS_META, .fontId = FONT_ID_SERIF, .textColor = T->textMuted }));
        }
    }
}

// A description with no newline is one paragraph. One with newlines is a
// bulleted list, a point per line, with the bullet in its own column so a
// wrapped line lines up with the text above it.
void DescText(Clay_String desc) {
    Clay_TextElementConfig config = CLAY_TEXT_CONFIG({ .fontSize = FS_BODY, .fontId = FONT_ID_SERIF, .lineHeight = BODY_LINE, .textColor = T->text });
    bool bulleted = false;
    for (int32_t c = 0; c < desc.length; c++) {
        if (desc.chars[c] == '\n') { bulleted = true; break; }
    }
    if (!bulleted) {
        CLAY_TEXT(desc, config);
        return;
    }
    CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 6 } }) {
        int32_t start = 0;
        for (int32_t c = 0; c <= desc.length; c++) {
            if (c < desc.length && desc.chars[c] != '\n') { continue; }
            Clay_String point = { .isStaticallyAllocated = desc.isStaticallyAllocated, .length = c - start, .chars = desc.chars + start };
            start = c + 1;
            CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0) } } }) {
                // A drawn dot in a narrow column, centred on the first line.
                // Not floating: the HTML renderer draws floating elements
                // outside the scrolling page, so they would not scroll with it.
                CLAY_AUTO_ID({ .layout = {
                    .sizing = { CLAY_SIZING_FIXED(BULLET_GUTTER), CLAY_SIZING_FIXED(BODY_LINE) },
                    .padding = { 2, 0, 1, 0 },
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
                } }) {
                    CLAY_AUTO_ID({
                        .layout = { .sizing = { CLAY_SIZING_FIXED(BULLET_SIZE), CLAY_SIZING_FIXED(BULLET_SIZE) } },
                        .backgroundColor = T->textMuted,
                        .cornerRadius = CLAY_CORNER_RADIUS(BULLET_SIZE / 2),
                    }) {}
                }
                CLAY_TEXT(point, config);
            }
        }
    }
}

// The shared row behind both the project and experience lists: text on the
// left, artwork on the right. A row carries either a logo (experience) or a
// thumbnail (projects), never both, so one aspect parameter serves whichever
// is present. The link is optional too.
void EntryRow(Clay_ElementId id, bool mobileScreen, Clay_String date, Clay_String title, Clay_String org, Clay_String note, Clay_String desc, Clay_String stack, Clay_String linkLabel, Icon linkIcon, Clay_String url, Clay_String logo, float imageAspect, Clay_String thumb, bool thumbBorder, int index) {
    CLAY(id, {
        .layout = {
            .sizing = { CLAY_SIZING_GROW(0) },
            .layoutDirection = mobileScreen ? CLAY_TOP_TO_BOTTOM : CLAY_LEFT_TO_RIGHT,
            .childGap = mobileScreen ? 14 : 24,
            // Centres the artwork against the text; no effect when stacked.
            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
            .padding = { 0, 0, 20, 20 },
        },
        .border = { .width = { .bottom = 1 }, .color = T->rule },
    }) {
        CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 8 } }) {
            TitleAndDate(mobileScreen, title, date);
            if (org.length > 0 || note.length > 0) {
                OrgLine(mobileScreen, org, note);
            }
            DescText(desc);
            if (stack.length > 0) {
                CLAY_TEXT(stack, CLAY_TEXT_CONFIG({ .fontSize = FS_MONO, .fontId = FONT_ID_MONO, .textColor = T->textMuted }));
            }
            if (linkLabel.length > 0) {
                IconLink(CLAY_IDI("EntryLink", index), linkLabel, linkIcon, url);
            }
        }
        if (thumb.length > 0) {
            CLAY(CLAY_IDI("EntryThumb", index), {
                .layout = { .sizing = { mobileScreen ? CLAY_SIZING_GROW(0) : CLAY_SIZING_FIXED(THUMB_WIDTH) } },
                // The box takes the image's own ratio, so nothing is
                // cropped or letterboxed. 0 falls back to 16:10.
                .aspectRatio = { imageAspect > 0 ? imageAspect : THUMB_ASPECT },
                .image = { .imageData = FrameAllocateString(thumb) },
                .border = { .width = { thumbBorder, thumbBorder, thumbBorder, thumbBorder }, .color = T->rule },
            }) {}
        }
        if (logo.length > 0) {
            Logo(CLAY_IDI("EntryLogo", index), logo, imageAspect, LOGO_WIDTH, LOGO_HEIGHT, !mobileScreen);
        }
    }
}

// -- Pages ----------------------------------------------------------------

// A section heading on the home page that opens the full section. Plain text:
// size and the space above it do the separating.
void HomeHeading(uint32_t section) {
    CLAY(CLAY_IDI("HomeHeading", section), {
        .layout = { .padding = { 0, 0, 0, 2 } }, // keeps the border off descenders
        .backgroundColor = T->bg,
        .border = { .width = { .bottom = 1 }, .color = Clay_Hovered() ? T->accent : T->bg },
        .userData = FrameAllocateCustomData((CustomHTMLData) { .cursorPointer = true }),
    }) {
        bool hovered = Clay_Hovered();
        Clay_OnHover(HandleSectionLink, (void *)section);
        CLAY_TEXT(SECTION_LABELS[section], CLAY_TEXT_CONFIG({
            .fontSize = FS_H2, .fontId = FONT_ID_SERIF_MEDIUM, .textColor = hovered ? T->accent : T->text, .userData = PASSTHROUGH }));
    }
}

// Just the arrow: dark, teal on hover, faint when there is nowhere to go.
void CarouselButton(int index, Clay_String label, int32_t step, bool enabled) {
    CLAY(CLAY_IDI("CarouselButton", index), {
        .layout = { .sizing = { CLAY_SIZING_FIXED(32), CLAY_SIZING_FIXED(28) }, .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER } },
        .backgroundColor = T->bg,
        .userData = FrameAllocateCustomData((CustomHTMLData) { .cursorPointer = true }),
    }) {
        bool hovered = Clay_Hovered();
        Clay_OnHover(HandleCarouselButton, (void *)step);
        CLAY_TEXT(label, CLAY_TEXT_CONFIG({
            .fontSize = FS_H2, .fontId = FONT_ID_SERIF, .textColor = !enabled ? T->rule : (hovered ? T->accent : T->text), .userData = PASSTHROUGH }));
    }
}

// A heading with the two buttons that move the row beneath it.
void CarouselHeader(uint32_t carousel) {
    Clay_ScrollContainerData scroll = Clay_GetScrollContainerData(Clay_GetElementId(CAROUSELS[carousel]));
    float x = scroll.found ? -scroll.scrollPosition->x : 0;
    bool loops = carousel == CAROUSEL_SKILLS;
    bool atEnd = !loops && scroll.found && x + scroll.scrollContainerDimensions.width >= scroll.contentDimensions.width - 1;
    // One item per press, so the row always comes to rest with an item at its
    // left edge. Skill cards are evenly spaced; project cells are measured.
    // Counting from where the row is heading keeps quick presses adding up.
    carouselAt[carousel] = x;
    float period = SKILLS_COUNT * (SKILL_CARD_WIDTH + CELL_GAP);
    float heading = carouselHeading[carousel];
    if (heading >= 0 && loops) { // the loop may have hopped a copy over since
        while (heading - x > period / 2) { heading -= period; }
        while (x - heading > period / 2) { heading += period; }
    }
    if (heading >= 0 && (heading - x < 2 && x - heading < 2)) { heading = -1; } // arrived
    carouselHeading[carousel] = heading;
    float from = heading >= 0 ? heading : x;
    float back = 0, forward = 0;
    if (loops) {
        // The row drifts, so the nearest edge may be only a few pixels off and a
        // press would barely move it. Skip to an edge at least a third of a card
        // away, so every press moves visibly.
        float pitch = SKILL_CARD_WIDTH + CELL_GAP;
        float least = pitch / 3;
        forward = ((int32_t)((from + least) / pitch) + 1) * pitch - x;
        float b = from - least;
        int32_t k = (int32_t)(b / pitch);
        if (k * pitch >= b) { k--; }
        back = (k + 1) * pitch <= b ? (k + 1) * pitch - x : k * pitch - x;
    } else if (scroll.found) {
        Clay_ElementData row = Clay_GetElementData(Clay_GetElementId(CAROUSELS[carousel]));
        for (uint32_t i = 0; i < PROJECT_COUNT; i++) {
            float start = Clay_GetElementData(CLAY_IDI("HomeCell", i)).boundingBox.x - row.boundingBox.x;
            if (start < from - 2) { back = start - x; }
            if (start > from + 2 && forward == 0) { forward = start - x; }
        }
    }

    CLAY(CLAY_IDI("CarouselHeader", carousel), { .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .childGap = 6, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } } }) {
        if (carousel == CAROUSEL_PROJECTS) {
            HomeHeading(SECTION_PROJECTS);
        } else {
            // Skills has no page of its own, so its heading is not a link.
            CLAY_TEXT(CLAY_STRING("Skills"), CLAY_TEXT_CONFIG({ .fontSize = FS_H2, .fontId = FONT_ID_SERIF_MEDIUM, .textColor = T->text }));
        }
        CLAY_AUTO_ID({ .layout = { .sizing = { .width = CLAY_SIZING_GROW(0) } } }) {}
        CarouselButton(carousel * 2, CLAY_STRING("\xe2\x80\xb9"), (int32_t)back, loops || x > 0);
        CarouselButton(carousel * 2 + 1, CLAY_STRING("\xe2\x80\xba"), (int32_t)forward, !atEnd);
    }
}

// Every project in one sideways-scrolling row: swipe, trackpad or the buttons.
void ProjectCarousel() {
    CarouselHeader(CAROUSEL_PROJECTS);
    CLAY(CLAY_ID("HomeCarousel"), {
        .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .childGap = CELL_GAP },
        .clip = { .horizontal = true, .childOffset = Clay_GetScrollOffset() },
    }) {
        for (uint32_t i = 0; i < PROJECT_COUNT; i++) {
            float aspect = PROJECTS[i].homeAspect > 0 ? PROJECTS[i].homeAspect
                         : PROJECTS[i].thumbAspect > 0 ? PROJECTS[i].thumbAspect : THUMB_ASPECT;
            CLAY(CLAY_IDI("HomeCell", i), {
                .layout = { .sizing = { CLAY_SIZING_FIXED(CELL_HEIGHT * aspect) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 8, .padding = { 0, 0, 0, 4 } },
                .backgroundColor = T->bg,
                .userData = FrameAllocateCustomData((CustomHTMLData) { .cursorPointer = true }),
            }) {
                bool hovered = Clay_Hovered();
                Clay_OnHover(HandleProjectLink, (void *)i);
                CLAY(CLAY_IDI("HomeThumb", i), {
                    .layout = { .sizing = { CLAY_SIZING_GROW(0) } },
                    .aspectRatio = { aspect },
                    .image = { .imageData = FrameAllocateString(PROJECTS[i].thumb) },
                    .border = { .width = { 1, 1, 1, 1 }, .color = hovered ? T->accent : T->rule },
                }) {}
                // Underlined on hover only, like the section headings.
                CLAY_AUTO_ID({
                    .layout = { .padding = { 0, 0, 0, 2 } },
                    .border = { .width = { .bottom = 1 }, .color = hovered ? T->accent : T->bg },
                }) {
                    CLAY_TEXT(PROJECTS[i].title, CLAY_TEXT_CONFIG({
                        .fontSize = FS_META, .fontId = FONT_ID_SERIF,
                        .textColor = hovered ? T->accent : T->text, .userData = PASSTHROUGH }));
                }
            }
        }
    }
}

// A job or a degree in brief: one line of text and a small logo on the right.
void HomeEntry(uint32_t section, uint32_t i, const Experience *e, bool mobileScreen) {
    CLAY(CLAY_IDI("HomeEntry", section * 100 + i), { .layout = {
        .sizing = { CLAY_SIZING_GROW(0) }, .childGap = 16, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
        .padding = { 0, 0, 4, 4 },
    } }) {
        CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 4 } }) {
            TitleAndDate(mobileScreen,
                e->homeRole.length > 0 ? e->homeRole : e->role,
                e->homePeriod.length > 0 ? e->homePeriod : e->period);
            CLAY_TEXT(e->home, CLAY_TEXT_CONFIG({ .fontSize = FS_BODY, .fontId = FONT_ID_SERIF, .lineHeight = BODY_LINE, .textColor = T->text }));
        }
        Logo(CLAY_IDI("HomeLogo", section * 100 + i), e->logo, e->logoAspect, HOME_LOGO_WIDTH, HOME_LOGO_HEIGHT, true);
    }
}

// Two to a row. Widths are shared out by aspect ratio, so both photos come out
// the same height and the row fills the column with nothing cropped.
void InterestPhotos(uint32_t i) {
    const Interest *interest = &INTERESTS[i];
    if (interest->photos[0].src.length == 0) { return; }
    CLAY(CLAY_IDI("InterestPhotos", i), { .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = PHOTO_GAP } }) {
        for (uint32_t row = 0; row < INTEREST_EXTRAS && interest->photos[row].src.length > 0; row += 2) {
            float total = interest->photos[row].aspect + (row + 1 < INTEREST_EXTRAS ? interest->photos[row + 1].aspect : 0);
            CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .childGap = PHOTO_GAP } }) {
                for (uint32_t n = row; n < row + 2 && n < INTEREST_EXTRAS && interest->photos[n].src.length > 0; n++) {
                    uint32_t index = i * INTEREST_EXTRAS + n;
                    CLAY(CLAY_IDI("InterestPhotoButton", index), {
                        .layout = { .sizing = { CLAY_SIZING_PERCENT(interest->photos[n].aspect / total) } },
                        .backgroundColor = T->bg,
                        .userData = FrameAllocateCustomData((CustomHTMLData) { .cursorPointer = true }),
                    }) {
                        Clay_OnHover(HandlePhoto, (void *)(index + 1));
                        CLAY(CLAY_IDI("InterestPhoto", index), {
                            .layout = { .sizing = { CLAY_SIZING_GROW(0) } },
                            .aspectRatio = { interest->photos[n].aspect },
                            .image = { .imageData = FrameAllocateString(interest->photos[n].src) },
                        }) {}
                    }
                }
            }
        }
    }
}

// Spotify players, two across, one on phones. An odd one out takes the whole row. index.html turns an image whose
// address contains /embed/ into a cover that loads the player when clicked.
void InterestPlayers(uint32_t i, bool mobileScreen) {
    const Interest *interest = &INTERESTS[i];
    if (interest->spotify[0].length == 0) { return; }
    uint32_t perRow = mobileScreen ? 1 : 2;
    CLAY(CLAY_IDI("InterestPlayers", i), { .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = CELL_GAP } }) {
        for (uint32_t row = 0; row < INTEREST_EXTRAS && interest->spotify[row].length > 0; row += perRow) {
            bool alone = row + 1 >= INTEREST_EXTRAS || interest->spotify[row + 1].length == 0;
            CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .childGap = CELL_GAP } }) {
                for (uint32_t n = row; n < row + perRow && n < INTEREST_EXTRAS && interest->spotify[n].length > 0; n++) {
                    CLAY(CLAY_IDI("InterestPlayer", i * INTEREST_EXTRAS + n), {
                        .layout = { .sizing = { CLAY_SIZING_PERCENT(alone ? 1.0f : 1.0f / perRow), CLAY_SIZING_FIXED(PLAYER_HEIGHT) } },
                        .image = { .imageData = FrameAllocateString(interest->spotify[n]) },
                    }) {}
                }
            }
        }
    }
}

// Trailers in one row, stacked on phones.
void InterestVideos(uint32_t i, bool mobileScreen) {
    const Interest *interest = &INTERESTS[i];
    if (interest->videos[0].length == 0) { return; }
    CLAY(CLAY_IDI("InterestVideos", i), { .layout = {
        .sizing = { CLAY_SIZING_GROW(0) }, .childGap = CELL_GAP,
        .layoutDirection = mobileScreen ? CLAY_TOP_TO_BOTTOM : CLAY_LEFT_TO_RIGHT,
    } }) {
        for (uint32_t n = 0; n < INTEREST_EXTRAS && interest->videos[n].length > 0; n++) {
            CLAY(CLAY_IDI("InterestVideo", i * INTEREST_EXTRAS + n), {
                .layout = { .sizing = { CLAY_SIZING_GROW(0) } },
                .aspectRatio = { 16.0f / 9.0f },
                .image = { .imageData = FrameAllocateString(interest->videos[n]) },
            }) {}
        }
    }
}

// Icon in a fixed gutter, text in its own column, so a wrapped second line
// lines up with the first rather than the icon.
void InterestRow(uint32_t i, bool showExtras, bool mobileScreen) {
    const Interest *interest = &INTERESTS[i];
    uint16_t pad = showExtras ? 20 : 0;
    CLAY(CLAY_IDI("Interest", i), {
        .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 12, .padding = { 0, 0, pad, pad } },
        .border = { .width = { .bottom = showExtras ? 1 : 0 }, .color = T->rule },
    }) {
        CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .childGap = INTEREST_GUTTER - 22 } }) {
            CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_FIXED(22) } } }) {
                // Emoji draw low in the line box; a shorter line lifts them
                // level with the text.
                CLAY_TEXT(interest->icon, CLAY_TEXT_CONFIG({
                    .fontSize = FS_BODY, .fontId = FONT_ID_SERIF, .lineHeight = BODY_LINE - 8, .textColor = T->text }));
            }
            CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0) } } }) {
                CLAY_TEXT(interest->text, CLAY_TEXT_CONFIG({
                    .fontSize = FS_BODY, .fontId = FONT_ID_SERIF, .lineHeight = BODY_LINE, .textColor = T->text }));
            }
        }
        // Lined up with the text, except on phones, where they need the width.
        if (showExtras) {
            CLAY_AUTO_ID({ .layout = {
                .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 12,
                .padding = { mobileScreen ? 0 : INTEREST_GUTTER, 0, 0, 0 },
            } }) {
                if (interest->links[0].url.length > 0) {
                    CLAY_AUTO_ID({ .layout = { .childGap = 16 } }) {
                        for (uint32_t n = 0; n < INTEREST_EXTRAS && interest->links[n].url.length > 0; n++) {
                            IconLink(CLAY_IDI("InterestLink", i * INTEREST_EXTRAS + n), interest->links[n].label, (Icon) {}, interest->links[n].url);
                        }
                    }
                }
                InterestPhotos(i);
                InterestPlayers(i, mobileScreen);
                InterestVideos(i, mobileScreen);
            }
        }
    }
}

void InterestsPage(bool mobileScreen) {
    CLAY(CLAY_ID("Interests"), { .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM } }) {
        PageTitle(SECTION_LABELS[SECTION_INTERESTS]);
        for (uint32_t i = 0; i < INTERESTS_COUNT; i++) {
            InterestRow(i, true, mobileScreen);
        }
    }
}

// One card per group, in a row that scrolls like the projects but loops.
void HomeSkills() {
    LOOP_TARGET = Clay_GetElementId(CAROUSELS[CAROUSEL_SKILLS]).id;
    LOOP_PERIOD = SKILLS_COUNT * (SKILL_CARD_WIDTH + CELL_GAP);
    CLAY(CLAY_ID("HomeSkills"), { .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 10 } }) {
        CarouselHeader(CAROUSEL_SKILLS);
        CLAY(CLAY_ID("SkillCarousel"), {
            .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .childGap = CELL_GAP },
            .clip = { .horizontal = true, .childOffset = Clay_GetScrollOffset() },
        }) {
            for (uint32_t card = 0; card < SKILLS_COUNT * SKILL_COPIES; card++) {
                uint32_t g = card % SKILLS_COUNT;
                CLAY(CLAY_IDI("SkillCard", card), {
                    .layout = { .sizing = { CLAY_SIZING_FIXED(SKILL_CARD_WIDTH), CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 10, .padding = { 16, 8, 14, 16 } },
                    .border = { .width = { 1, 1, 1, 1 }, .color = T->rule },
                }) {
                    CLAY_TEXT(SKILLS[g].group, CLAY_TEXT_CONFIG({ .fontSize = FS_TITLE, .fontId = FONT_ID_SERIF_MEDIUM, .textColor = T->text }));
                    for (uint32_t row = 0; row < SKILLS_PER_GROUP && SKILLS[g].skills[row].name.length > 0; row += SKILL_COLUMNS) {
                        CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0) } } }) {
                            for (uint32_t n = row; n < row + SKILL_COLUMNS && n < SKILLS_PER_GROUP && SKILLS[g].skills[n].name.length > 0; n++) {
                                CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_PERCENT(1.0f / SKILL_COLUMNS) }, .childGap = 8, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } } }) {
                                    CLAY(CLAY_IDI("SkillLogo", card * SKILLS_PER_GROUP + n), {
                                        .layout = { .sizing = { CLAY_SIZING_FIXED(22) } },
                                        .aspectRatio = { 1 },
                                        .image = { .imageData = (void *)&SKILLS[g].skills[n].logo },
                                    }) {}
                                    CLAY_TEXT(SKILLS[g].skills[n].name, CLAY_TEXT_CONFIG({ .fontSize = FS_META, .fontId = FONT_ID_SERIF, .textColor = T->text }));
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

void HomePage(bool mobileScreen) {
    CLAY(CLAY_ID("Intro"), { .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 8 } }) {
        PageTitle(CLAY_STRING("Calvin Yeung"));
        CLAY_TEXT(CLAY_STRING("Came to computing from political science. Now at UBC, drawn to the layers underneath \xe2\x80\x94 networks, operating systems, databases, types, and language runtimes."), CLAY_TEXT_CONFIG({
            .fontSize = FS_TITLE, .fontId = FONT_ID_SERIF, .lineHeight = 28, .textColor = T->text }));
        CLAY(CLAY_ID("IntroLinks"), { .layout = { .childGap = 16, .padding = { 0, 0, 4, 0 } } }) {
            IconLink(CLAY_IDI("IconLink", 1), CLAY_STRING("GitHub"), ICON_GITHUB, CLAY_STRING("https://github.com/calvinKLyeung"));
            IconLink(CLAY_IDI("IconLink", 2), CLAY_STRING("LinkedIn"), ICON_LINKEDIN, CLAY_STRING("https://www.linkedin.com/in/calvin-kin-lok-yeung"));
        }
    }
    CLAY(CLAY_ID("HomeProjects"), { .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 10 } }) {
        ProjectCarousel();
    }
    CLAY(CLAY_ID("HomeExperience"), { .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 10 } }) {
        HomeHeading(SECTION_EXPERIENCE);
        for (uint32_t i = 0; i < EXPERIENCE_COUNT; i++) {
            HomeEntry(SECTION_EXPERIENCE, i, &EXPERIENCE[i], mobileScreen);
        }
    }
    CLAY(CLAY_ID("HomeEducation"), { .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 10 } }) {
        HomeHeading(SECTION_EDUCATION);
        for (uint32_t i = 0; i < EDUCATION_COUNT; i++) {
            HomeEntry(SECTION_EDUCATION, i, &EDUCATION[i], mobileScreen);
        }
    }
    HomeSkills();
    CLAY(CLAY_ID("HomeInterests"), { .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 12 } }) {
        HomeHeading(SECTION_INTERESTS);
        for (uint32_t i = 0; i < INTERESTS_COUNT; i++) {
            InterestRow(i, false, mobileScreen);
        }
    }
}

void ProjectsPage(bool mobileScreen) {
    CLAY(CLAY_ID("Projects"), { .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM } }) {
        PageTitle(SECTION_LABELS[SECTION_PROJECTS]);
        CLAY(CLAY_ID("FilterRow"), { .layout = { .childGap = 4, .padding = { 0, 0, 12, 0 } } }) {
            for (uint32_t lang = LANG_ALL; lang < FILTERS_SHOWN; lang++) {
                FilterButton(lang);
            }
        }

        int shown = 0;
        for (uint32_t i = 0; i < PROJECT_COUNT; i++) {
            const Project *p = &PROJECTS[i];
            if (ACTIVE_FILTER != LANG_ALL && p->lang != ACTIVE_FILTER) {
                continue;
            }
            shown++;
            // Leave .url off a project (closed source, NDA, coursework) and
            // the repo link is omitted rather than rendered as a dead button.
            Clay_String repoLabel = p->url.length > 0 ? CLAY_STRING("repo") : (Clay_String) {};
            EntryRow(CLAY_IDI("Project", i), mobileScreen, p->year, p->title, (Clay_String) {}, (Clay_String) {}, p->desc, p->stack, repoLabel, ICON_GITHUB, p->url, (Clay_String) {}, p->thumbAspect, p->thumb, p->thumbBorder, (int)i);
        }
        if (shown == 0) {
            CLAY(CLAY_ID("ProjectsEmpty"), { .layout = { .padding = { 0, 0, 32, 32 } } }) {
                CLAY_TEXT(CLAY_STRING("Nothing in that language yet."), CLAY_TEXT_CONFIG({
                    .fontSize = FS_BODY, .fontId = FONT_ID_SERIF, .textColor = T->textMuted }));
            }
        }
    }
}

// Experience and Education. Ids are offset by section so they never collide
// with each other or with the project rows.
void EntriesPage(uint32_t section, const Experience *entries, uint32_t count, bool mobileScreen) {
    CLAY(CLAY_IDI("Entries", section), { .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM } }) {
        PageTitle(SECTION_LABELS[section]);
        for (uint32_t i = 0; i < count; i++) {
            const Experience *e = &entries[i];
            uint32_t index = section * 100 + i;
            Clay_String paperLabel = e->url.length > 0 ? CLAY_STRING("paper") : (Clay_String) {};
            EntryRow(CLAY_IDI("Entry", index), mobileScreen, e->period, e->role, e->org, e->note, e->desc, (Clay_String) {}, paperLabel, ICON_PAPER, e->url, e->logo, e->logoAspect, (Clay_String) {}, false, (int)index);
        }
    }
}

void FooterBar() {
    // Only worth offering on a page that is taller than the window.
    Clay_ScrollContainerData scroll = Clay_GetScrollContainerData(Clay_GetElementId(CLAY_STRING("OuterScrollContainer")));
    bool scrolls = scroll.found && scroll.contentDimensions.height > scroll.scrollContainerDimensions.height + 1;
    CLAY(CLAY_ID("Footer"), {
        // On phones the centred lines reach the corner the effects button sits
        // in, so leave room to scroll them clear of it.
        .layout = { .sizing = { CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 8, .childAlignment = { .x = CLAY_ALIGN_X_CENTER },
                    .padding = { 20, 20, 14, SEASON != SEASON_NONE && windowWidth < 608 ? EFFECTS_BUTTON_SIZE + EFFECTS_BUTTON_MARGIN : 14 } },
        .border = { .width = { .top = 1 }, .color = T->line },
    }) {
        if (scrolls) {
            CLAY(CLAY_ID("BackToTop"), {
                .layout = { .childGap = 6, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }, .padding = { 0, 0, 0, 1 } },
                .backgroundColor = T->bg,
                .border = { .width = { .bottom = 1 }, .color = Clay_Hovered() ? T->accent : T->bg },
                .userData = FrameAllocateCustomData((CustomHTMLData) { .cursorPointer = true }),
            }) {
                bool hovered = Clay_Hovered();
                Clay_OnHover(HandleBackToTop, 0);
                CLAY_TEXT(CLAY_STRING("\xe2\x96\xb2"), CLAY_TEXT_CONFIG({ // a triangle pointing up
                    .fontSize = 14, .fontId = FONT_ID_SERIF, .textColor = hovered ? T->accent : T->text, .userData = PASSTHROUGH }));
                CLAY_TEXT(CLAY_STRING("Back to top"), CLAY_TEXT_CONFIG({
                    .fontSize = FS_BODY, .fontId = FONT_ID_SERIF, .textColor = hovered ? T->accent : T->text, .userData = PASSTHROUGH }));
            }
        }
        // One line on wider screens; on phones the links drop below the name.
        bool narrow = windowWidth < 608;
        CLAY(CLAY_ID("FooterLine"), { .layout = { .layoutDirection = narrow ? CLAY_TOP_TO_BOTTOM : CLAY_LEFT_TO_RIGHT, .childGap = narrow ? 6 : 16, .childAlignment = { .x = CLAY_ALIGN_X_CENTER } } }) {
            CLAY_TEXT(CLAY_STRING("Calvin Yeung, Vancouver, BC"), CLAY_TEXT_CONFIG({ .fontSize = FS_BODY, .fontId = FONT_ID_SERIF, .textColor = T->text }));
            CLAY(CLAY_ID("FooterLinks"), { .layout = { .childGap = 16 } }) {
                IconLink(CLAY_ID("FooterSource"), CLAY_STRING("Source"), ICON_GITHUB, CLAY_STRING("https://github.com/calvinKLyeung/calvinKLyeung.github.io"));
                // The official video only plays on YouTube itself, so this opens
                // it there, at the chorus.
                IconLink(CLAY_ID("FooterDoNotClick"), CLAY_STRING("Do not click"), (Icon) {}, CLAY_STRING("https://www.youtube.com/watch?v=dQw4w9WgXcQ&t=43s"));            }
        }
    }
}

// A round button in the bottom-right corner, always on screen, that turns the
// seasonal effect on and off: the season's emoji, crossed out while it is off.
// It sits under the lightbox.
void EffectsButton() {
    CLAY(CLAY_ID("EffectsButton"), {
        .layout = { .sizing = { CLAY_SIZING_FIXED(EFFECTS_BUTTON_SIZE), CLAY_SIZING_FIXED(EFFECTS_BUTTON_SIZE) }, .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER } },
        .floating = {
            .attachTo = CLAY_ATTACH_TO_ROOT, .zIndex = 5, .offset = { -EFFECTS_BUTTON_MARGIN, -EFFECTS_BUTTON_MARGIN },
            .attachPoints = { .element = CLAY_ATTACH_POINT_RIGHT_BOTTOM, .parent = CLAY_ATTACH_POINT_RIGHT_BOTTOM },
        },
        // The nav strip's colour, turning to the accent on hover: darker on the
        // light bands, lighter on summer's dark one.
        .backgroundColor = Clay_Hovered() ? T->accent : T->band,
        .cornerRadius = CLAY_CORNER_RADIUS(EFFECTS_BUTTON_SIZE / 2),
        .userData = FrameAllocateCustomData((CustomHTMLData) { .cursorPointer = true }),
    }) {
        bool hovered = Clay_Hovered();
        Clay_OnHover(HandleEffectsToggle, 0);
        Clay_Color color = T->text;
        color.a = EFFECTS_ON ? 255 : 110;
        // The text box is centred, but the serif font's line leaves room below
        // the emoji, which would otherwise sit low; this lifts it to the middle.
        CLAY(CLAY_ID("EffectsButtonIcon"), { .layout = { .padding = { .bottom = EFFECTS_ICON_LIFT } } }) {
            CLAY_TEXT(SEASON_ICONS[SEASON], CLAY_TEXT_CONFIG({
                .fontSize = EFFECTS_ICON_SIZE, .fontId = FONT_ID_SERIF, .textColor = color, .userData = PASSTHROUGH }));
        }
        if (!EFFECTS_ON) {
            CLAY(CLAY_ID("EffectsButtonSlash"), {
                .layout = { .sizing = { CLAY_SIZING_FIXED(EFFECTS_BUTTON_SIZE), CLAY_SIZING_FIXED(EFFECTS_BUTTON_SIZE) } },
                .floating = {
                    .attachTo = CLAY_ATTACH_TO_PARENT, .zIndex = 6,
                    .attachPoints = { .element = CLAY_ATTACH_POINT_CENTER_CENTER, .parent = CLAY_ATTACH_POINT_CENTER_CENTER },
                    .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
                },
                .image = { .imageData = FrameAllocateString(hovered ? T->slash : T->slashFaded) },
            }) {}
        }
    }
}

// One photo as large as the window allows, over a dark sheet. Pressing anywhere
// closes it.
void Lightbox(bool mobileScreen) {
    uint32_t index = LIGHTBOX - 1;
    float aspect = INTERESTS[index / INTEREST_EXTRAS].photos[index % INTEREST_EXTRAS].aspect;
    Clay_String src = INTERESTS[index / INTEREST_EXTRAS].photos[index % INTEREST_EXTRAS].src;
    float margin = mobileScreen ? 8 : 40;
    float width = windowWidth - margin * 2;
    if (width > (windowHeight - margin * 2) * aspect) { width = (windowHeight - margin * 2) * aspect; }
    CLAY(CLAY_ID("Lightbox"), {
        .layout = { .sizing = { CLAY_SIZING_FIXED(windowWidth), CLAY_SIZING_FIXED(windowHeight) }, .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER } },
        .floating = { .attachTo = CLAY_ATTACH_TO_ROOT, .zIndex = 10 },
        .backgroundColor = { 34, 34, 34, 235 },
        .userData = FrameAllocateCustomData((CustomHTMLData) { .cursorPointer = true }),
    }) {
        Clay_OnHover(HandlePhoto, 0);
        CLAY(CLAY_ID("LightboxPhoto"), {
            .layout = { .sizing = { CLAY_SIZING_FIXED(width) } },
            .aspectRatio = { aspect },
            .image = { .imageData = FrameAllocateString(src) },
        }) {}
        CLAY(CLAY_ID("LightboxClose"), {
            .floating = {
                .attachTo = CLAY_ATTACH_TO_PARENT, .zIndex = 11, .offset = { -16, 8 },
                .attachPoints = { .element = CLAY_ATTACH_POINT_RIGHT_TOP, .parent = CLAY_ATTACH_POINT_RIGHT_TOP },
                .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
            },
        }) {
            CLAY_TEXT(CLAY_STRING("\xc3\x97"), CLAY_TEXT_CONFIG({ // a multiplication sign, as a cross
                .fontSize = FS_H1, .fontId = FONT_ID_SERIF, .textColor = T->bg, .userData = PASSTHROUGH }));
        }
    }
}

// -- Layout ---------------------------------------------------------------

typedef struct
{
    Clay_Vector2 clickOrigin;
    Clay_Vector2 positionOrigin;
    bool mouseDown;
} ScrollbarData;

ScrollbarData scrollbarData = (ScrollbarData) {};

Clay_RenderCommandArray CreateLayout(bool mobileScreen) {
    LOOP_TARGET = 0;
    Clay_BeginLayout();
    CLAY(CLAY_ID("OuterContainer"), { .layout = { .layoutDirection = CLAY_TOP_TO_BOTTOM, .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) } }, .backgroundColor = T->bg }) {
        CLAY(CLAY_ID("OuterScrollContainer"), {
            .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM },
            .clip = { .vertical = true, .childOffset = Clay_GetScrollOffset() },
        }) {
            NavBar(mobileScreen);
            // Grows to fill the viewport so the footer sits at the bottom on
            // short pages, while still expanding past it on taller ones.
            CLAY(CLAY_ID("Centerer"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) }, .childAlignment = { .x = CLAY_ALIGN_X_CENTER } } }) {
                CLAY(CLAY_ID("Shell"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_GROW(.max = 800) },
                        .layoutDirection = CLAY_TOP_TO_BOTTOM,
                        .childGap = ACTIVE_SECTION == SECTION_HOME ? 56 : 40, // breathing room between home sections
                        .padding = { 20, 20, 20, 40 },
                    },
                }) {
                    switch (ACTIVE_SECTION) {
                        case SECTION_PROJECTS:   ProjectsPage(mobileScreen); break;
                        case SECTION_EXPERIENCE: EntriesPage(SECTION_EXPERIENCE, EXPERIENCE, EXPERIENCE_COUNT, mobileScreen); break;
                        case SECTION_EDUCATION:  EntriesPage(SECTION_EDUCATION, EDUCATION, EDUCATION_COUNT, mobileScreen); break;
                        case SECTION_INTERESTS:  InterestsPage(mobileScreen); break;
                        default:                 HomePage(mobileScreen); break;
                    }
                }
            }
            FooterBar();
        }
    }

    if (SEASON != SEASON_NONE) {
        EffectsButton();
    }

    if (LIGHTBOX > 0) {
        Lightbox(mobileScreen);
    }

    if (!mobileScreen && ACTIVE_RENDERER_INDEX == 1) {
        Clay_ScrollContainerData scrollData = Clay_GetScrollContainerData(Clay_GetElementId(CLAY_STRING("OuterScrollContainer")));
        Clay_Color scrollbarColor = T->textMuted;
        scrollbarColor.a = 90;
        if (scrollbarData.mouseDown) {
            scrollbarColor.a = 180;
        } else if (Clay_PointerOver(Clay_GetElementId(CLAY_STRING("ScrollBar")))) {
            scrollbarColor.a = 140;
        }
        float scrollHeight = scrollData.scrollContainerDimensions.height - 12;
        CLAY(CLAY_ID("ScrollBar"), {
            .floating = { .offset = { .x = -6, .y = -(scrollData.scrollPosition->y / scrollData.contentDimensions.height) * scrollHeight + 6}, .zIndex = 1, .parentId = Clay_GetElementId(CLAY_STRING("OuterScrollContainer")).id, .attachPoints = {.element = CLAY_ATTACH_POINT_RIGHT_TOP, .parent = CLAY_ATTACH_POINT_RIGHT_TOP }, .attachTo = CLAY_ATTACH_TO_PARENT },
            .layout = { .sizing = {CLAY_SIZING_FIXED(10), CLAY_SIZING_FIXED((scrollHeight / scrollData.contentDimensions.height) * scrollHeight)} },
            .backgroundColor = scrollbarColor,
            .cornerRadius = CLAY_CORNER_RADIUS(5)
        }) {}
    }
    return Clay_EndLayout(0);
}

bool debugModeEnabled = false;

CLAY_WASM_EXPORT("SetScratchMemory") void SetScratchMemory(void * memory) {
    frameArena.memory = memory;
}

CLAY_WASM_EXPORT("UpdateDrawFrame") Clay_RenderCommandArray UpdateDrawFrame(float width, float height, float mouseWheelX, float mouseWheelY, float mousePositionX, float mousePositionY, bool isTouchDown, bool isMouseDown, bool arrowKeyDownPressedThisFrame, bool arrowKeyUpPressedThisFrame, bool dKeyPressedThisFrame, float deltaTime) {
    frameArena.offset = 0;
    windowWidth = width;
    windowHeight = height;
    Clay_SetLayoutDimensions((Clay_Dimensions) { width, height });
    Clay_ScrollContainerData scrollContainerData = Clay_GetScrollContainerData(Clay_GetElementId(CLAY_STRING("OuterScrollContainer")));

    if (resetScrollNextFrame) {
        if (scrollContainerData.scrollPosition) {
            scrollContainerData.scrollPosition->y = 0;
        }
        resetScrollNextFrame = false;
    }

    if (dKeyPressedThisFrame) {
        debugModeEnabled = !debugModeEnabled;
        Clay_SetDebugModeEnabled(debugModeEnabled);
    }
    Clay_SetCullingEnabled(ACTIVE_RENDERER_INDEX == 1);
    Clay_SetExternalScrollHandlingEnabled(ACTIVE_RENDERER_INDEX == 0);

    Clay__debugViewHighlightColor = (Clay_Color) {172, 208, 208, 120};

    Clay_SetPointerState((Clay_Vector2) {mousePositionX, mousePositionY}, isMouseDown || isTouchDown);

    if (!isMouseDown) {
        scrollbarData.mouseDown = false;
    }

    if (isMouseDown && !scrollbarData.mouseDown && Clay_PointerOver(Clay_GetElementId(CLAY_STRING("ScrollBar")))) {
        scrollbarData.clickOrigin = (Clay_Vector2) { mousePositionX, mousePositionY };
        scrollbarData.positionOrigin = *scrollContainerData.scrollPosition;
        scrollbarData.mouseDown = true;
    } else if (scrollbarData.mouseDown) {
        if (scrollContainerData.contentDimensions.height > 0) {
            Clay_Vector2 ratio = (Clay_Vector2) {
                scrollContainerData.contentDimensions.width / scrollContainerData.scrollContainerDimensions.width,
                scrollContainerData.contentDimensions.height / scrollContainerData.scrollContainerDimensions.height,
            };
            if (scrollContainerData.config.vertical) {
                scrollContainerData.scrollPosition->y = scrollbarData.positionOrigin.y + (scrollbarData.clickOrigin.y - mousePositionY) * ratio.y;
            }
            if (scrollContainerData.config.horizontal) {
                scrollContainerData.scrollPosition->x = scrollbarData.positionOrigin.x + (scrollbarData.clickOrigin.x - mousePositionX) * ratio.x;
            }
        }
    }

    if (arrowKeyDownPressedThisFrame) {
        if (scrollContainerData.contentDimensions.height > 0) {
            scrollContainerData.scrollPosition->y = scrollContainerData.scrollPosition->y - 50;
        }
    } else if (arrowKeyUpPressedThisFrame) {
        if (scrollContainerData.contentDimensions.height > 0) {
            scrollContainerData.scrollPosition->y = scrollContainerData.scrollPosition->y + 50;
        }
    }

    Clay_UpdateScrollContainers(isTouchDown, (Clay_Vector2) {mouseWheelX, mouseWheelY}, deltaTime);
    // Not a number on the very first frame, and long after the tab was hidden.
    frameSeconds = deltaTime > 0 ? (deltaTime < 0.05f ? deltaTime : 0.05f) : 0;
    bool isMobileScreen = windowWidth < 608;
    if (debugModeEnabled) {
        isMobileScreen = windowWidth < 950;
    }
    Clay_RenderCommandArray commands = CreateLayout(isMobileScreen);
    if (targetProject >= 0) {
        SCROLL_TO = (int32_t)Clay_GetElementData(CLAY_IDI("Project", targetProject)).boundingBox.y;
        targetProject = -1;
    }
    return commands;
    //----------------------------------------------------------------------------------
}

// Dummy main() to please cmake - TODO get wasm working with cmake on this example
int main() {
    return 0;
}
