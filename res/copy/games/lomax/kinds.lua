-- What kinds of objects are for and what their numbers mean. The game recognizes a kind by the first four letters of its name,
-- so a new kind that starts the same way as one of these works like it.
local M = {}

-- In the order of the toolbar.
M.categories = {
    "pot", "moneybag", "magicBox", "enemy", "obstacle", "platform", "climbing", "water", "door", "waker", "control", "scenery",
    "other"
}

-- parameters: names of the texts, in order, false for those that do nothing.
-- flags: { value, name of the text, name of the hint }, those that work on their own.
-- choices: groups of flags that exclude each other: { name of the text, all their bits, options }, where an option is
-- { value, name of the text, other values that the game takes the same way }.
-- start: what a new one gets.
local kinds = {
    Pots = { "pot", flags = { { 1, "OnlyIfLost", "OnlyIfLostHint" } } },
    Mone = { "moneybag" },
    Geld = { "moneybag" },
    Magi = { "magicBox", choices = { { "Throws", 7, {
        { 1, "ThrowsAnywhere" }, { 0, "ThrowsUp" }, { 2, "ThrowsLeft", { 3, 6, 7 } }, { 4, "ThrowsRight", { 5 } }
    } } }, start = { flags = 1 } },

    Slim = { "enemy" }, Cowb = { "enemy" }, Drac = { "enemy" }, Pira = { "enemy" }, Were = { "enemy" }, Thie = { "enemy" },
    Zomb = { "enemy" }, Muta = { "enemy" }, Henc = { "enemy" }, Bees = { "enemy" }, Bats = { "enemy" }, Barr = { "enemy" },
    Shar = { "enemy", flags = { { 1, "SharkJumps" } } }, Blow = { "enemy" }, Evil = { "enemy" }, Airs = { "enemy" },
    Dood = { "enemy", parameters = { "Every", "Zombies" }, start = { 60, 2, flags = 8192 } },
    Maja = {
        "enemy", parameters = { "RangeX", "RangeY", "SpeedX", "SpeedY" }, start = { 0, 128, 0, 8 }
    },

    Spit = { "obstacle", parameters = { "Every", "FirstWait" }, start = { 60, 0 } },
    Spik = { "obstacle" }, Pile = { "obstacle" }, EndS = { "obstacle" }, Obst = { "obstacle" }, Onmo = { "obstacle" },
    Wall = { "obstacle", parameters = { "Layers" }, start = { 5 } },
    Pinb = {
        "obstacle", parameters = { "Length", "SwingSpeed", "SwingPull", "SwingWidth", "Ahead" }, start = { 100, 100, 2, 100, 0 }
    },
    Boul = {
        "obstacle", parameters = { "Speed", "Every" }, choices = { { "ComesFrom", 1, { { 0, "FromRight" }, { 1, "FromLeft" } } } }, start = { 200, 40 }
    },
    Ball = { "obstacle", parameters = { "Every" }, start = { 120 } },
    Flue = { "obstacle", parameters = { "TurnSpeed", "TurnAside" }, start = { 6, 512 } },

    Mega = {
        "platform", parameters = { "RangeX", "RangeY", "SpeedX", "SpeedY", "Chain" },
        choices = { { "Moves", 7, {
            { 0, "MovesAlways", { 2 } }, { 1, "MovesOnceStoodOn" }, { 3, "MovesWithHero" }, { 4, "SinksForGood", { 5 } },
            { 6, "SinksAndReturns", { 7 } }
        } } },
        flags = { { 8, "Floats", "FloatsHint" }, { 16, "Hookable" } },
        start = { 96, 0, 3, 0, 0, flags = 24 }
    },
    Rota = {
        "platform", parameters = { "Length", "Platforms", "Speed", "StartAngle" },
        flags = { { 1, "StaysLevel" }, { 2, "TurnsWithHero" } }, start = { 64, 5, -3, 64 }
    },
    Mind = { "platform", parameters = { "Length", "RestAngle" }, start = { 100, 80 } },
    Skyl = {
        "platform", parameters = { "SpeedX", "SpeedY", "Range" }, flags = { { 1, "SpeedOfHero" }, { 2, "JerksAtEnd" } },
        start = { 200, 100, 320, flags = 3 }
    },
    Swin = {
        "platform", parameters = { "Length", "SwingSpeed", "SwingPull", "Tilts", "Ahead" }, start = { 64, 80, 3, 40, 0 }
    },
    Flow = { "platform", parameters = { "Length", "RestAngle" }, flags = { { 1, "GoesAround" } }, start = { 96, 40 } },
    Fall = { "platform", parameters = { "LyingAngle" }, choices = { { "Falls", 1, { { 0, "FallsRight" }, { 1, "FallsLeft" } } } }, start = { 45 } },
    Loos = { "platform", parameters = { "MostTilt" }, flags = { { 1, "TiltsLeft" } }, start = { 64 } },
    Frag = { "platform" }, Sees = { "platform" }, Tonn = { "platform" }, Tumb = { "platform" }, Turm = { "platform" },
    Cloc = { "platform" },

    Jump = { "climbing" }, Pole = { "climbing" },
    Rope = { "climbing", parameters = { "RopeLength" }, start = { 4 } },
    Buzz = { "climbing", parameters = { "Every", "FirstWait" }, start = { 60, 0 } },
    Bubb = { "climbing", parameters = { "Every" }, start = { 120 } },
    Smok = { "climbing", parameters = { false }, flags = { { 1, "LiftsHero" } }, start = { flags = 1 } },

    Wate = { "water", flags = { { 1, "Mirrored" } } },
    Whal = { "water", parameters = { "StartAngle", "RestTime" }, choices = { { "Goes", 1, { { 0, "WayRight" }, { 1, "WayLeft" } } } }, start = { 0, 0 } },
    Viss = { "water", choices = { { "Goes", 1, { { 0, "WayRight" }, { 1, "WayLeft" } } } } },
    Boot = { "water" },
    Trir = { "water", parameters = { "SailTime" }, start = { 240 } },
    Mast = { "water", choices = { { "Goes", 1, { { 0, "WayRight" }, { 1, "WayLeft" } } } }, flags = { { 2, "ComesBack" } } },
    Kipp = { "water", parameters = { "StartAngle" }, choices = { { "OnWater", 1, { { 0, "Rocks" }, { 1, "TipsOver" } } } }, start = { 0 } },
    Coff = { "water", parameters = { "Every", "FirstWait" }, start = { 120, 0 } },

    Star = { "door", start = { flags = 16384 } }, Fini = { "door" }, Exit = { "door" }, Revi = { "door" },
    Supe = { "door", choices = { { "PadThrows", 1, { { 0, "ToBack" }, { 1, "ToFront" } } } }, flags = { { 2, "ViewStays", "ViewStaysHint" } } },
    Brid = { "door", parameters = { "BridgeRise" }, flags = { { 1, "ViewStays" } }, start = { 0 } },
    Bret = { "door", parameters = { "BridgeRise" }, flags = { { 1, "ViewStays" } }, start = { 0 } },
    Hang = { "door", parameters = { "BridgeRise" }, flags = { { 1, "ViewStays" } }, start = { 0 } },

    Gene = { "waker", start = { 96 } },
    Loro = { "control", parameters = { "TextNumber" }, start = { 0 } },
    Time = { "control", parameters = { "Seconds" }, start = { 60, flags = 16384 } },
    Musi = { "control", parameters = { "Song" }, flags = { { 1, "SongEnds", "SongEndsHint" } }, start = { 1, flags = 16384 } },
    Forc = { "control", parameters = { "Speed" }, start = { 100 } },
    Lock = { "control", parameters = { "CameraY" }, start = { flags = 16384 } },
    Zoom = { "control", parameters = { "Red", "Green", "Blue" }, start = { 50, 50, 50, flags = 16384 } },
    Scro = {
        "control", parameters = { "SpeedX", "PaceX", "SpeedY", "PaceY", "OffsetX", "OffsetY", "OnlyPart" },
        flags = { { 1, "OnlyPartOn", "OnlyPartHint" } }, start = { 0, 100, 0, 100, flags = 16384 }
    },

    Para = {
        "scenery", parameters = { "EveryX", "EveryY", "SpeedX", "PaceX", "SpeedY", "PaceY", "Opacity", "OffsetY" },
        flags = { { 1, "Swings" }, { 2, "Higher" } }, start = { 0, 0, 0, 100, 0, 100, flags = 16384 }
    },
    Fore = { "scenery" }, Mapf = { "scenery" }, Flas = { "scenery" }, Bird = { "scenery" },
    Ufos = { "scenery", parameters = { "Every", "SpeedX", "SpeedY" }, start = { 10, -300, 0 } },
}

-- What a new object is at first, when the map has it.
M.usual = { platform = "Mega", climbing = "Jump", door = "Exit", control = "Musi", scenery = "Fore" }

local unknown = { "other" }

function M.get(name) return kinds[name:sub(1, 4)] or unknown end

function M.categoryOf(name) return M.get(name)[1] end

-- Makes the object one of this kind, with the usual numbers.
function M.create(obj, name)
    obj.logic = name
    local start = M.get(name).start or {}
    for i = 1, 8 do obj["user" .. i] = start[i] or 0 end
    obj.smarts = start.flags or 0
end

return M
