-- Switches and what they work. The meaning of parameters comes from the code and maps of the game.
local fields = include("fields")
local text, window = fields.text, fields.window
local lastTool, firstToy, lastToy = 22, 23, 32

local function tileUnder(obj, ctx)
    local under = ctx.tile(obj.x, obj.y)
    return under and under.attribute -- nothing when it isn't known
end

-- What a switch does depends on its tile. The next attribute is the same switch, pressed.
local switchKinds = {
    [51] = "SwitchToggle", [53] = "SwitchHold", [55] = "SwitchMulti", [57] = "SwitchOnce", [59] = "SwitchExclusive",
    [61] = "SwitchSecret", [63] = "SwitchTimed", [65] = "SwitchPlate",
}
local plate = 65
-- Something that has to be broken or dug up first.
local covers = { [30] = true, [31] = true, [33] = true, [34] = true }

local function switchKind(attribute)
    return attribute % 2 == 0 and not covers[attribute] and attribute - 1 or attribute
end

local switch = window("Switch", { "smarts" }, function(obj, v, ctx)
    local under = tileUnder(obj, ctx)
    local kind = under and switchKind(under)
    return {
        kind and { kind = "label", label = text(covers[kind] and "SwitchCovered" or switchKinds[kind] or "SwitchMissing") },
        { kind = "links", link = "switches", incoming = true, label = text("Operates"), hint = text("OperatesHint"), rows = 5 },
        (kind == plate or v.original.smarts ~= 0) and fields.itemChoice("smarts", "Needs", 1, lastToy),
    }
end, { moved = fields.placeOnTile })

local function triggerKind(attribute)
    if attribute >= 113 and attribute <= 116 then return "TriggerCycle" end
    if attribute >= 15 and attribute <= 18 then return "TriggerArrow" end
    if attribute >= 93 and attribute <= 110 then return "TriggerBridge" end
    return covers[attribute] and "TriggerCovered" or "TriggerMissing"
end

local function switches() return { kind = "links", link = "switches", hint = text("SwitchesHint"), rows = 5 } end

local trigger = window("Trigger", { "points", "damage", "health" }, function(obj, v, ctx)
    local under = tileUnder(obj, ctx)
    local kind = under and triggerKind(under)
    local cycles = kind == "TriggerCycle"
    return {
        kind and { kind = "label", label = text(kind) },
        switches(),
        fields.time("points", "Delay"),
        fields.time("damage", cycles and "CycleOn" or "ActiveTime", "ActiveTimeHint"),
        (cycles or v.original.health ~= 0) and fields.time("health", "CycleOff", "CycleOffHint"),
    }
end)

local secretTrigger = window("SecretTrigger", { "smarts", "points", "damage" }, function()
    local shown = fields.number("smarts", "SecretTile", 65535, "SecretTileHint")
    shown.pickTile = true
    return { switches(), shown, fields.time("points", "Delay"), fields.time("damage", "ActiveTime", "ActiveTimeHint") }
end)

local checkpoint = window("Checkpoint", { "score", "points" }, function()
    return {
        switches(),
        { kind = "label", label = text("AddsTime") },
        fields.number("score", "Minutes", 99),
        fields.number("points", "Seconds", 5999),
    }
end)

-- The third kind makes a way back, whose place and destination are in other parameters.
local teleporter = window("Teleporter", { "smarts" }, function(obj, v)
    return {
        fields.place(obj, "destination", "Destination", "speedX", "speedY"),
        fields.choice("smarts", "Works", {
            { value = 0, label = text("AlwaysOpen") }, { value = 1, label = text("OneUse") },
        }, v.original.smarts),
    }
end, { places = { destination = { "speedX", "speedY" } }, moved = function() end })

-- Opens a wormhole somewhere else, and another one for the way back once someone goes through.
local secretTeleporter = window("SecretTeleporter", { "speed" }, function(obj)
    return {
        fields.place(obj, "gate", "Gate", "score", "points"),
        fields.place(obj, "destination", "Destination", "speedX", "speedY"),
        fields.place(obj, "wayBack", "WayBack", "powerup", "damage"),
        fields.time("speed", "OpenTime"),
    }
end, { places = { gate = { "score", "points" }, destination = { "speedX", "speedY" }, wayBack = { "powerup", "damage" } } })

local secretLevel = window("SecretLevel", { "powerup", "damage" }, function()
    return {
        { kind = "label", label = text("SecretLevelInfo") },
        fields.itemChoice("powerup", "NeedsTool", 1, lastTool),
        fields.itemChoice("damage", "NeedsToy", firstToy, lastToy),
    }
end)

local voices = {}
for i, id in ipairs({ 811, 812, 813 }) do voices[i] = { value = id, label = tostring(id) } end
local voice = window("Voice", { "smarts", "health" }, function(obj, v)
    return { fields.choice("smarts", "VoiceGroup", voices, v.original.smarts), fields.number("health", "VoiceNumber", 14) }
end)

return {
    switch = switch, trigger = trigger, secretTrigger = secretTrigger, checkpoint = checkpoint,
    teleporter = teleporter, secretTeleporter = secretTeleporter, secretLevel = secretLevel, voice = voice,
}
