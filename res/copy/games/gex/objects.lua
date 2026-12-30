-- What the numbers of an object mean, as far as it's known.
local objects = {}

-- Marks: they have no pictures, and most of them aren't seen in the game.
objects.markType = "0"

-- An object has numbered registers. Each one that is found in maps has a field.
objects.registers = { 6, 8, 9, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 26 }
objects.registerFields = {
    "speed", "frameDelay", "moveResX", "score", "points", "powerup", "damage", "health", "counter", "tweakX", "tweakY",
    "direction", "faceDir", "timeDelay"
}
objects.fieldOf = {}
for i, number in ipairs(objects.registers) do objects.fieldOf[number] = objects.registerFields[i] end

function objects.register(obj, number) return obj[objects.fieldOf[number]] end

-- How the window shows a register. One place, speed and the like is 65536 in the map, and a step of the game takes 1/30 s:
-- "factor" makes pixels and seconds of it. "unique": each object needs its own, so new ones don't copy it.
local perSecond, whole = 30 / 65536, 1 / 65536
local function choice(...)
    local options = {}
    for i, name in ipairs({ ... }) do options[i] = { value = i - 1, label = "EditObj_Gex." .. name } end
    return { kind = "choice", options = options }
end
local function numbered(from, to)
    local options = {}
    for i = from, to do options[#options + 1] = { value = i, label = tostring(i - from + 1) } end
    return { kind = "choice", options = options }
end
objects.views = {
    PathSpeed = { factor = perSecond, hint = "PathSpeedHint" }, PathLimit = { factor = perSecond, hint = "PathLimitHint" },
    PathAcceleration = { factor = perSecond * 30, hint = "PathSpeedHint" },
    Path = { hint = "PathHint" }, PathStep = { hint = "PathStepHint" }, RoadPath = {},
    PathFlags = {
        kind = "flags", { 1, "PathStops" }, { 2, "PathFalls" }, { 16, "PathWaits" }, { 2048, "PathGoesOn" }, { 4, "PathPendulum" },
        { 16384, "PathReturns" }, { 8, "PathBackwards" }, { 128, "SolidSides" }
    },
    PictureSpeed = { factor = perSecond, hint = "PictureSpeedHint" },
    SwingAcross = {}, SwingDown = {}, PaceAcross = { factor = whole, hint = "PaceHint" }, PaceDown = { factor = whole, hint = "PaceHint" },
    SwingFlags = { kind = "flags", { 1, "SmoothAcross" }, { 2, "SmoothDown" } },
    OwnNumber = { unique = true, hint = "OwnNumberHint" }, LeadsTo = { unique = true, hint = "LeadsToHint" },
    DoorWay = choice("DoorStruck", "DoorOpen", "DoorOut", "DoorPulls"),
    DoorLevel = { kind = "level", same = true },
    OpensLevel = { kind = "level" }, Which = numbered(0, 2), Picture = {},
    SwitchColor = { kind = "choice", hint = "SwitchColorHint", options = {
        { value = 1, label = "1" }, { value = 2, label = "2" }, { value = 3, label = "3" }
    } },
    FenceSide = { kind = "choice", hint = "FenceSideHint", options = {
        { value = 0, label = "EditObj_Gex.FenceLeft" }, { value = 1, label = "EditObj_Gex.FenceRight" },
        { value = 2, label = "EditObj_Gex.FenceTop" }, { value = 3, label = "EditObj_Gex.FenceBottom" }
    } },
    PlaceNumber = { unique = true, hint = "PlaceNumberHint" }, OtherPlace = { unique = true, hint = "OtherPlaceHint" },
    PlaceLevel = { kind = "level", none = true },
    PlaceFlags = {
        kind = "flags", { 1, "PlacePasses" }, { 256, "PlaceNoStop" }, { 512, "PlaceNeedsOpen" }, { 0x10000000, "PlaceSlow" },
        { 0x40000000, "PlaceUnseen" }
    },
    RoadLeft = { unique = true, hint = "RoadHint" }, RoadRight = { unique = true, hint = "RoadHint" },
    RoadUp = { unique = true, hint = "RoadHint" }, RoadDown = { unique = true, hint = "RoadHint" },
    RoadNumber = { unique = true }, RoadTo = { unique = true, hint = "PlaceNumberHint" },
    ScreenSize = { kind = "choice", options = {
        { value = 1, label = "EditObj_Gex.Small" }, { value = 2, label = "EditObj_Gex.Large" }
    } },
    OfPlace = { unique = true, hint = "PlaceNumberHint" },
    SpeedAcross = { factor = perSecond, hint = "CameraHint" }, SpeedDown = { factor = perSecond, hint = "CameraHint" },
    Seconds = {}, Occasion = { hint = "OccasionHint" }, OccasionNeeded = { hint = "OccasionHint" },
    Distance = { factor = whole, hint = "DistanceHint" },
    TubeEnd = { kind = "flags", { 1, "TubeBlows" }, { 2, "TubeHidden" } },
    TubeWay = choice("Left", "Right", "Up", "Down"),
    PowerFlags = { kind = "flags", { 1, "PowerSpins" }, { 2, "PowerFalls" } },
    Number = {}, SceneryFront = {},
}
for _, view in pairs(objects.views) do view.kind = view.kind or "number" end

-- The value has a bit for being there from the start, wherever the camera is.
local fromStart = 16384
function objects.valueOf(obj) return obj.smarts % fromStart end
function objects.isFromStart(obj) return math.floor(obj.smarts / fromStart) % 2 == 1 end
function objects.join(value, always) return value + (always and fromStart or 0) end

local startValue = 1
function objects.isStart(obj) return obj.logic == objects.markType and objects.valueOf(obj) == startValue end

-- The hero finishes a level by entering a television.
local television = 0x70
function objects.isEnd(obj) return objects.valueOf(obj) == television end

-- Known values. "registers" are those that matter, in the order of the window; "group" is the animation the game begins with.
local path = {
    { 15, "Path" }, { 16, "PathStep" }, { 13, "PathSpeed" }, { 18, "PathLimit" }, { 14, "PathAcceleration" }, { 19, "PathFlags" }
}
local alongPath = { { 12, "PictureSpeed" } }
for _, entry in ipairs(path) do alongPath[#alongPath + 1] = entry end
local swing = {
    { 18, "SwingAcross" }, { 16, "PaceAcross" }, { 17, "SwingDown" }, { 15, "PaceDown" }, { 19, "SwingFlags" }
}
local pipe = { { 19, "OwnNumber" }, { 18, "LeadsTo" } }
objects.known = {
    [0x00] = { name = "Decoration", registers = { { 12, "PictureSpeed" } } },
    [startValue] = { name = "Start", marker = "start" },
    [0x04] = { name = "Scenery", marker = "scenery", registers = { { 12, "Number" }, { 13, "SceneryFront" } } },
    [0x03] = { name = "Platform", registers = alongPath },
    [0x78] = { name = "Platform", registers = alongPath },
    [television] = { name = "Television" },
    [0x72] = { name = "Remote", registers = { { 12, "OpensLevel" }, { 13, "Which" }, { 14, "Picture" } } },
    [0x73] = { name = "Door", registers = { { 12, "DoorWay" }, { 19, "OwnNumber" }, { 18, "LeadsTo" }, { 6, "DoorLevel" } } },
    [0x74] = { name = "Switch", registers = { { 19, "SwitchColor" } } },
    [0x75] = { name = "Key" },
    [0x79] = { name = "Hazard" },
    [0x7B] = { name = "Text", text = true },
    [0x81] = { name = "Pipe", registers = pipe },
    [0xD2] = { name = "Pipe", registers = pipe },
    [0xCE] = { name = "Fence", marker = "fence", registers = { { 12, "FenceSide" } } },
    [0xDA] = { name = "SwingingPlatform", registers = swing },
    [0xDB] = { name = "SwingingHazard", registers = swing },
    [0xDC] = { name = "Place", marker = "place", registers = {
        { 12, "PlaceNumber" }, { 13, "PlaceLevel" }, { 15, "PlaceFlags" }, { 14, "OtherPlace" },
        { 16, "RoadLeft" }, { 17, "RoadRight" }, { 18, "RoadUp" }, { 19, "RoadDown" }
    } },
    [0xDD] = { name = "Road", marker = "road", registers = { { 12, "RoadNumber" }, { 13, "RoadTo" }, { 15, "RoadPath" } } },
    [0xDF] = { name = "MapHero" },
    [0xE9] = { name = "Lens", marker = "camera" },
    [0xEF] = { name = "Camera", marker = "camera", registers = { { 12, "SpeedAcross" }, { 13, "SpeedDown" } } },
    [0x101] = { name = "Checkpoint", group = 2, registers = { { 19, "OwnNumber" } } },
    [0x106] = { name = "Signpost", registers = { { 12, "OfPlace" } } },
    [0x10E] = { name = "LevelScreen", registers = { { 13, "OfPlace" }, { 12, "ScreenSize" } } },
    [0x10F] = { name = "TubeMouth", registers = { { 14, "TubeWay" }, { 13, "TubeEnd" } } },
    [0x131] = { name = "Storm" },
    [0x133] = { name = "Glow" },
    [0x135] = { name = "Decoration" },
    [0x137] = { name = "Fly", group = 1 },
    [0x13A] = { name = "Board" },
    [0x141] = { name = "Clock", marker = "clock", registers = { { 12, "Seconds" } } },
    [0x142] = { name = "BonusRules" },
    [0x160] = { name = "Sign", text = true },
    [0x172] = { name = "Speech", marker = "speech", registers = { { 12, "Occasion" }, { 13, "OccasionNeeded" } } },
    [0x173] = { name = "DeepBar" },
    [0x174] = { name = "Reach", marker = "camera", registers = { { 12, "Distance" } } },
}

-- What stands out by its looks. The game has no names for them, these come from the pictures.
objects.looks = {
    [0x06] = "Axeman", [0x07] = "LizardMonster", [0x08] = "Tomato", [0x0C] = "FireSpirit", [0x11] = "WheelRobot",
    [0x13] = "AlienGunner", [0x17] = "Spearman", [0x18] = "WhipLizard", [0x1B] = "Spider", [0x1C] = "Gorilla",
    [0x1D] = "Sumo", [0x1E] = "Sorcerer", [0x21] = "Rat", [0x22] = "Eel", [0x24] = "CartoonBird", [0x25] = "HangingGlove",
    [0x28] = "Karate", [0x29] = "Superhero", [0x2C] = "Guard", [0x35] = "FlyingTelevision", [0x36] = "CartRocket",
    [0x62] = "DragonHead", [0x65] = "Firecracker", [0x6C] = "Knife", [0x77] = "Basket", [0x7C] = "FallingAnvil",
    [0x7F] = "SlimyHand", [0x80] = "Carrot", [0x85] = "WallGlove", [0x87] = "FallingPiano", [0x8B] = "Rocket",
    [0x8C] = "FallingSafe", [0x8F] = "HangingStar", [0x91] = "SpikedBall", [0x92] = "Dynamite", [0x94] = "Coffin",
    [0x9F] = "BigBoulder", [0xA4] = "SmallBoulder", [0xA5] = "CrumblingBlock", [0xA6] = "SpikedBlock", [0xC0] = "Turret",
    [0xC9] = "Log", [0xE4] = "TurtleBoss", [0xFF] = "HangingMoon", [0x11E] = "FlyingEye", [0x128] = "Fish", [0x129] = "Squid",
    [0x13D] = "JungleBoulder", [0x147] = "ElectricArc", [0x184] = "HangingAnvil",
}

-- The others are named by the game's own table of values, when it's there: how it acts and what happens when it's touched.
local paths = { path = true, pathOnly = true, platform = true, scriptThenPath = true }
function objects.describe(value, values)
    if objects.known[value] then return objects.known[value] end
    local entry = values and values[value + 1]
    if not entry then return { name = "Object" } end
    local act, hit, group = entry.act or "none", entry.hit or "none", entry.group or 0
    local moves = paths[act]
    local name = "Active"
    if hit == "solid" or hit == "solidEnemy" and group ~= 10 and group ~= 11 then name = moves and "Platform" or "SolidThing"
    elseif hit == "hurt" then name = "Hazard"
    elseif hit ~= "none" and (group == 10 or group == 11) then name = "Enemy"
    elseif hit == "power" then name = "Item"
    elseif hit == "none" and not moves then name = "Decoration"
    elseif moves then name = "Moving" end
    return {
        name = objects.looks[value] or name, sort = name,
        registers = moves and alongPath or act == "decor" and { { 12, "PictureSpeed" } } or nil
    }
end

-- What an object is called on the map and on lists; "kind": any object of its type.
function objects.name(obj, usual, values, kind)
    local value = objects.valueOf(obj)
    if kind and usual then value = usual.value % fromStart end
    return "EditObj_Gex." .. objects.describe(value, values).name
end

-- Those whose name alone doesn't tell what they do have a line more.
objects.explained = {}
for _, name in ipairs({
    "Active", "Board", "BonusRules", "Camera", "Checkpoint", "DeepBar", "Fence", "Glow", "Key", "LevelScreen", "MapHero", "Reach", "Remote",
    "Signpost", "Speech", "Storm", "Switch", "Television", "TubeMouth"
}) do objects.explained[name] = true end

-- Things to swallow. Their pictures belong to the hero, so every level has them.
objects.powers = {
    { value = 0x39, name = "Life", frame = 0 }, { value = 0x3A, name = "Invincible", frame = 1 },
    { value = 0x3B, name = "Fast", frame = 2 }, { value = 0x3D, name = "FireShots", frame = 4 },
    { value = 0x3E, name = "IceShots", frame = 5 }, { value = 0x3F, name = "Bolts", frame = 6 },
    { value = 0x40, name = "MoreHealth", frame = 7 }, { value = 0x41, name = "HighJumps", frame = 8 },
    { value = 0x42, name = "AllHealth", frame = 9 }, { value = 0x130, name = "OneHealth", frame = 10 },
}
for _, power in ipairs(objects.powers) do
    objects.known[power.value] = { name = power.name, power = power, registers = { { 19, "PowerFlags" } } }
end

function objects.setPower(obj, power)
    obj.smarts = objects.join(power.value, objects.isFromStart(obj))
    obj[objects.fieldOf[12]] = power.frame
end

-- Makes a new object like "usual", which comes from the level. Numbers of doors and checkpoints are left for the user, because
-- each has its own.
function objects.prepare(obj, usual)
    if not usual then return end
    obj.smarts = usual.value
    obj.z = math.floor(usual.flags / 256) % 16
    obj.userFlags = usual.flags % 256
    local known = objects.known[objects.valueOf(obj)]
    local unique = {}
    for _, entry in ipairs(known and known.registers or {}) do unique[entry[1]] = objects.views[entry[2]].unique end
    for _, field in ipairs(objects.registerFields) do obj[field] = 0 end
    for _, pair in ipairs(usual.registers) do
        if objects.fieldOf[pair[1]] and not unique[pair[1]] then obj[objects.fieldOf[pair[1]]] = pair[2] end
    end
end

return objects
