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

objects.hints = {
    Speed = "SpeedHint", Acceleration = "SpeedHint", SpeedAcross = "SpeedHint", SpeedDown = "SpeedHint", Distance = "DistanceHint",
    PathFlags = "PathFlagsHint", OwnNumber = "OwnNumberHint", LeadsTo = "LeadsToHint"
}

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

-- Known values. "registers" names those that matter, "group" is the animation the game begins with.
local path = {
    [13] = "Speed", [14] = "Acceleration", [15] = "Path", [16] = "PathStep", [18] = "PathLimit", [19] = "PathFlags"
}
objects.known = {
    [startValue] = { name = "Start", marker = "start" },
    [0x04] = { name = "Scenery", marker = "scenery", registers = { [12] = "Number", [13] = "SceneryFront" } },
    [0x03] = { name = "Platform", registers = path },
    [0x78] = { name = "Platform", registers = path },
    [television] = { name = "Television" },
    [0x72] = { name = "Remote", registers = { [12] = "OpensLevel", [13] = "Which", [14] = "Picture" } },
    [0x73] = { name = "Door", registers = { [19] = "OwnNumber", [18] = "LeadsTo" } },
    [0x81] = { name = "Door", registers = { [19] = "OwnNumber", [18] = "LeadsTo" } },
    [0xD2] = { name = "Door", registers = { [19] = "OwnNumber", [18] = "LeadsTo" } },
    [0x74] = { name = "Switch" },
    [0x7B] = { name = "Text", text = true },
    [0xCE] = { name = "Fence", marker = "fence" },
    [0xDC] = { name = "Place", marker = "place", registers = { 
        [12] = "OwnNumber", [13] = "OpensLevel", [14] = "OtherPlace", [15] = "PlaceFlags",
        [16] = "RoadLeft", [17] = "RoadRight", [18] = "RoadUp", [19] = "RoadDown"
    } },
    [0xDD] = { name = "Road", marker = "road", registers = { [12] = "OwnNumber", [13] = "LeadsTo", [15] = "Path" } },
    [0xE9] = { name = "Lens", marker = "camera" },
    [0xEF] = { name = "Camera", marker = "camera", registers = { [12] = "SpeedAcross", [13] = "SpeedDown" } },
    [0x101] = { name = "Checkpoint", group = 2, registers = { [19] = "OwnNumber" } },
    [0x137] = { name = "Fly", group = 1 },
    [0x141] = { name = "Clock", marker = "clock", registers = { [12] = "Seconds" } },
    [0x160] = { name = "Sign", text = true },
    [0x172] = { name = "Speech", marker = "speech", registers = { [12] = "Occasion" } },
    [0x174] = { name = "Reach", marker = "camera", registers = { [12] = "Distance" } },
}

-- Things to swallow. Their pictures belong to the hero, so every level has them.
objects.powers = {
    { value = 0x39, name = "Life", frame = 0 }, { value = 0x3A, name = "Invincible", frame = 1 },
    { value = 0x3B, name = "Fast", frame = 2 }, { value = 0x3D, name = "FireShots", frame = 4 },
    { value = 0x3E, name = "IceShots", frame = 5 }, { value = 0x3F, name = "Bolts", frame = 6 },
    { value = 0x40, name = "MoreHealth", frame = 7 }, { value = 0x41, name = "HighJumps", frame = 8 },
    { value = 0x42, name = "AllHealth", frame = 9 }, { value = 0x130, name = "OneHealth", frame = 10 },
}
for _, power in ipairs(objects.powers) do objects.known[power.value] = { name = power.name, power = power } end

function objects.setPower(obj, power)
    obj.smarts = objects.join(power.value, objects.isFromStart(obj))
    obj[objects.fieldOf[12]] = power.frame
end

local unique = {
    OwnNumber = true, LeadsTo = true, OtherPlace = true, RoadLeft = true, RoadRight = true, RoadUp = true, RoadDown = true
}

-- Makes a new object like "usual", which comes from the level. Numbers of doors and checkpoints are left for the user, because
-- each has its own.
function objects.prepare(obj, usual)
    if not usual then return end
    obj.smarts = usual.value
    obj.z = math.floor(usual.flags / 256) % 16
    obj.userFlags = usual.flags % 256
    local known = objects.known[objects.valueOf(obj)]
    local names = known and known.registers or {}
    for _, field in ipairs(objects.registerFields) do obj[field] = 0 end
    for _, pair in ipairs(usual.registers) do
        local name = names[pair[1]]
        if objects.fieldOf[pair[1]] and not unique[name] then obj[objects.fieldOf[pair[1]]] = pair[2] end
    end
end

return objects
