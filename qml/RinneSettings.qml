import QtQuick
import Quickshell
import TheLine.Rinne

// Rinne's page in Settings (Add-ons › Rinne), made by the settings app from the manifest's `settings.object`: the rows
// (in the format of The Line's settings registry) and the values they read and write, which are RinneConfig's
// (~/.config/the-line/addons/rinne.json, which the shell watches: a change shows at once).
// Its own rows (kind "addon"): RinneScreens, RinneWorlds, RinneFavourites.
QtObject {
    id: root

    property var shell   // The Line's interface: which screens show Rinne, and changing them

    readonly property bool playing: RinneConfig.playing
    readonly property int speed: RinneConfig.speed
    readonly property string when: RinneConfig.when
    readonly property bool lockPlay: RinneConfig.lockPlay
    readonly property string battery: RinneConfig.battery
    readonly property string settled: RinneConfig.settled
    readonly property int settledDelay: RinneConfig.settledDelay
    readonly property int cell: RinneConfig.cell
    readonly property string rule: Catalogue.normalRule(RinneConfig.rule) || "B3/S23"
    readonly property string start: RinneConfig.start
    readonly property real density: RinneConfig.density
    readonly property string colors: RinneConfig.colors
    readonly property bool grid: RinneConfig.grid
    readonly property int gap: RinneConfig.gap
    readonly property int trail: RinneConfig.trail
    readonly property bool desktopDraw: RinneConfig.desktopDraw
    readonly property bool editPause: RinneConfig.editPause
    readonly property bool notifGliders: RinneConfig.notifGliders
    readonly property bool corruption: RinneConfig.corruption
    readonly property bool music: RinneConfig.music
    readonly property string patternsFolder: Catalogue.yoursDir

    // (a rule in its one spelling, whichever way it was typed, so that a named one is seen as itself)
    function set(key, value) {
        if (key === "rule")
            value = Catalogue.normalRule(value) || rule;
        RinneConfig.set(key, value);
    }

    // "Your patterns" opens the folder: it has to be there.
    Component.onCompleted: Quickshell.execDetached(["mkdir", "-p", Catalogue.yoursDir])

    readonly property var rows: [
        { group: "Wallpaper", key: "screens", kind: "addon", component: "RinneScreens", label: "On which screens",
          sub: "A screen taken off gets its picture back", keywords: "screens monitors wallpaper where", settings: root },
        { group: "Wallpaper", key: "playing", kind: "toggle", label: "Playing",
          sub: "SUPER+SHIFT+G plays or pauses it", keywords: "play pause run stop" },
        { group: "Wallpaper", key: "speed", kind: "slider", min: 1, max: 30, step: 1, unit: "gen/s", label: "Speed",
          sub: "Generations a second", keywords: "fast slow generations" },

        { group: "When it plays", key: "when", kind: "choice", label: "A screen draws",
          sub: "Desktop: no tiled or maximized window on its workspace", keywords: "when visible empty focused always gate",
          choices: [{ value: "always", label: "always" }, { value: "visible", label: "desktop" },
                    { value: "empty", label: "empty" }, { value: "focused", label: "focused" }] },
        { group: "When it plays", key: "lockPlay", kind: "toggle", label: "Behind the lock screen",
          sub: "It goes on there, slowly, instead of standing still", keywords: "lock screen locked living play" },
        { group: "When it plays", key: "battery", kind: "choice", label: "On battery",
          sub: "Unplugged", keywords: "battery power saving unplugged",
          choices: [{ value: "pause", label: "pause" }, { value: "slow", label: "half speed" }, { value: "keep", label: "keep going" }] },
        { group: "When it plays", key: "settled", kind: "choice", label: "When it settles",
          sub: "Nothing new for a while: a methuselah lands where it shows", keywords: "settled still stable add life methuselah",
          choices: [{ value: "add", label: "add life" }, { value: "keep", label: "keep going" }] },
        { group: "When it plays", key: "settledDelay", kind: "slider", min: 10, max: 120, step: 5, unit: "s", label: "Settled after",
          sub: "Of playing with nothing new", keywords: "settled delay wait" },

        { group: "World", key: "cell", kind: "stops", label: "Cell size",
          sub: "A new size starts the world again", keywords: "cell size pixels zoom big small",
          stops: [4, 5, 6, 8, 10, 12, 16, 20, 24, 32].map(n => ({ value: n, label: n + " px" })) },
        { group: "World", key: "rule", kind: "choice", label: "Rule",
          sub: "Life is Conway's; the compass lists the patterns of the rule", keywords: "rule life highlife conway b3/s23",
          choices: [{ value: "B3/S23", label: "Life" }, { value: "B36/S23", label: "HighLife" },
                    { value: "B3678/S34678", label: "Day & Night" }, { value: "B368/S245", label: "Morley" },
                    { value: "B36/S125", label: "2x2" }] },
        { group: "World", key: "rule", kind: "choice", label: "Fading rules",
          sub: "A dead cell fades out step by step, and nothing is born in it meanwhile",
          keywords: "rule generations states brian's brain star wars faders fireworks spirals",
          choices: [{ value: "B2/S/3", label: "Brian's Brain" }, { value: "B2/S345/4", label: "Star Wars" },
                    { value: "B2/S2/25", label: "Faders" }, { value: "B13/S2/21", label: "Fireworks" },
                    { value: "B234/S2/5", label: "Spirals" }] },
        { group: "World", key: "rule", kind: "text", label: "Any rule", placeholder: "B3/S23",
          sub: "B (births) and S (survivals), the neighbour counts; a third number: the states of a fading rule",
          keywords: "rule custom birth survival generations states",
          validate: "^[Bb][0-8]*/?[Ss][0-8]*(/[CcGg]?[0-9]+|[CcGg][0-9]+)?$|^[0-8]*/[0-8]*(/[0-9]+)?$" },
        { group: "World", key: "start", kind: "choice", label: "Start with",
          sub: "When the shell starts", keywords: "start restore last random empty",
          choices: [{ value: "last", label: "last world" }, { value: "random", label: "random soup" }, { value: "empty", label: "empty" }] },
        { group: "World", key: "density", kind: "slider", min: 0.05, max: 0.6, step: 0.05, decimals: 2, label: "Soup density",
          sub: "How full a random soup is", keywords: "density random soup" },

        { group: "Screens", key: "ownWorld", kind: "addon", component: "RinneWorlds", label: "Linked worlds",
          sub: "Linked screens share one world; a click gives a screen one of its own", keywords: "link linked own world screens map",
          settings: root },

        { group: "Look", key: "colors", kind: "choice", label: "Colours",
          sub: "Accent: the cells in the accent colour", keywords: "colour color accent grey black white mono",
          choices: [{ value: "mono", label: "black & white" }, { value: "greys", label: "greys" }, { value: "accent", label: "accent" }] },
        { group: "Look", key: "grid", kind: "toggle", label: "Grid",
          sub: "The gaps between cells drawn", keywords: "grid lines gap" },
        { group: "Look", key: "gap", kind: "slider", min: 0, max: 2, step: 1, unit: "px", label: "Gap",
          sub: "Between cells", keywords: "gap space cells" },
        { group: "Look", key: "trail", kind: "slider", min: 0, max: 15, step: 1, unit: "gen", label: "Trail",
          sub: "Dead cells fade for this long (a fading rule has its own)", keywords: "trail fade ghost" },

        { group: "Drawing", key: "desktopDraw", kind: "toggle", label: "Draw on the bare desktop",
          sub: "Left drag draws, right button: the patterns", keywords: "draw desktop mouse click" },
        { group: "Drawing", key: "editPause", kind: "toggle", label: "Pause while editing",
          sub: "The editor (SUPER+G) stops the world while it is open", keywords: "editor pause edit" },
        { group: "Drawing", key: "favourites", kind: "addon", component: "RinneFavourites", label: "Favourites",
          sub: "Keys 1 to 9 in the editor arm these", keywords: "favourites favorites keys 1 9 patterns" },

        { group: "Extras", key: "notifGliders", kind: "toggle", label: "Notification gliders",
          sub: "A toast sends a glider in under the line", keywords: "notification toast glider" },
        { group: "Extras", key: "corruption", kind: "toggle", label: "Idle corruption",
          sub: "Before the idle dim, patterns burn the screens black; any input rolls it back", keywords: "idle corruption dim burn black" },
        { group: "Extras", key: "music", kind: "toggle", label: "Music",
          sub: "While the visualiser runs (SUPER+M), each bass hit drops some life in", keywords: "music visualiser visualizer beat bass sound cava" },

        { group: "Patterns", key: "patternsFolder", kind: "link", url: "file://" + Catalogue.yoursDir, label: "Your patterns",
          sub: ".rle and .cells files: the editor's Ctrl+S saves there", keywords: "patterns folder yours files rle cells" },
        { group: "Patterns", key: "patternCount", kind: "info", label: "In the compass",
          sub: Catalogue.families.map(f => f.patterns.length + " " + f.name.toLowerCase()).join(" · "),
          value: Catalogue.families.reduce((n, f) => n + f.patterns.length, 0) + " patterns",
          keywords: "patterns catalogue count lexicon" }
    ]
}
