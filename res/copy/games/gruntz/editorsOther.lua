-- Bricks, texts, puddles, places for computer players, sounds and decorations.
local fields = include("fields")
local text, window = fields.text, fields.window

-- Objects that only belong to a team.
local function ofTeam(title, still)
    return window(title, { "smarts" }, function(obj, v)
        return { fields.choice("smarts", "Team", fields.teams, v.original.smarts) }
    end, still and { moved = function() end } or nil)
end

-- The rectangle says which teams know the color of the bricks from the start.
local sides = { "x1", "y1", "x2", "y2" }
local brick = window("Brick", {}, function()
    local result = { { kind = "label", label = text("BrickKnown") } }
    for i, team in ipairs(fields.teams) do
        result[#result + 1] = { kind = "checkbox", id = sides[i], label = team.label }
    end
    return result
end, {
    open = function(obj, v)
        for _, side in ipairs(sides) do v[side] = obj.moveRect[side] ~= 0 end
    end,
    changed = function(obj, v, ctx, field)
        local r = obj.moveRect
        r[field] = v[field] and 1 or 0
        obj.moveRect = r
    end,
})

local helpText = window("Text", { "smarts", "health", "damage" }, function(obj, v)
    return {
        fields.number("smarts", "TextID", 65535, "TextIDHint"),
        fields.choice("health", "Difficulty", {
            { value = 0, label = text("Always") }, { value = 1, label = text("OnlyEasy") },
            { value = 2, label = text("NotEasy") },
        }, v.original.health),
        fields.time("damage", "ReturnTime", "ReturnTimeHint"),
    }
end)

local colors = {
    "Orange", "Green", "Blue", "Red", "Purple", "Yellow", "HotPink", "Black", "DarkBlue", "DarkGreen", "Turquoise",
    "DarkRed", "Pink", "DarkYellow", "Grey", "Cyan", "White"
}
local colorChoices = {}
for i, color in ipairs(colors) do colorChoices[i] = { value = i - 1, label = text("Color" .. color) } end
local puddle = window("Puddle", { "score" }, function(obj, v)
    return { fields.choice("score", "Color", colorChoices, v.original.score) }
end)

local levelTime = window("LevelTime", { "score", "points" }, function()
    return { fields.number("score", "Minutes", 99), fields.number("points", "Seconds", 5999) }
end)

-- Without an area it's heard everywhere.
local ambient = window("Ambient", { "anim", "damage" }, function(obj, v)
    return {
        { kind = "sound", id = "anim", invalid = v.anim == "" and v.original.anim ~= "" },
        fields.number("damage", "Volume", 100, "VolumeHint"),
        { kind = "checkbox", id = "everywhere", label = text("Everywhere") },
        not v.everywhere and { kind = "area", id = "area", label = text("HeardIn") },
    }
end, {
    open = function(obj, v)
        v.area = { obj.minX, obj.minY, obj.maxX, obj.maxY }
        v.everywhere = obj.minX == 0 and obj.minY == 0 and obj.maxX == 0 and obj.maxY == 0
    end,
    changed = function(obj, v, ctx, field)
        if field ~= "everywhere" and field ~= "area" then return end
        if v.everywhere then
            obj.minX, obj.minY, obj.maxX, obj.maxY = 0, 0, 0, 0
            return
        end
        local area = v.area
        if area[1] == 0 and area[2] == 0 and area[3] == 0 and area[4] == 0 then
            area = { math.max(obj.x - 320, 0), math.max(obj.y - 240, 0), obj.x + 320, obj.y + 240 }
            v.area = area
        end
        obj.minX, obj.minY, obj.maxX, obj.maxY = area[1], area[2], area[3], area[4]
    end,
    moved = function() end,
})

local spikes = window("ToobSpikez", { "imageSet" }, function()
    return {
        {
            kind = "imageChoice", id = "imageSet",
            options = {
                { value = "GAME_TOOBSPIKEZHORIZ", imageSet = "GAME_TOOBSPIKEZHORIZ", label = text("Horizontal") },
                { value = "GAME_TOOBSPIKEZVERT", imageSet = "GAME_TOOBSPIKEZVERT", label = text("Vertical") },
            }
        },
    }
end)

-- Animated ones have a logic of their own. Only the first and the last use the depth from the map.
local layers = {
    { still = "EyeCandy", animated = "EyeCandyAni", label = text("LayerAmong"), depth = true },
    { still = "BehindCandy", animated = "BehindCandyAni", label = text("LayerBehind") },
    { still = "FrontCandy", animated = "FrontCandyAni", label = text("LayerFront") },
    { still = "DoNothing", label = text("LayerDepth"), depth = true },
}
local function logicOf(v)
    local layer = layers[v.layer]
    return v.animated and layer.animated or layer.still
end
local layerChoices = {}
for i, layer in ipairs(layers) do layerChoices[i] = { value = i, label = layer.label } end

local decoration = window("Decoration", { "imageSet", "z" }, function(obj, v)
    local layer = layers[v.layer]
    return {
        {
            kind = "image", id = "imageSet", invalid = v.imageSet == "",
            groups = { { label = text("LevelImages"), prefix = "LEVEL_" }, { label = text("OtherImages") } }
        },
        { kind = "choice", id = "layer", label = text("Layer"), options = layerChoices },
        layer.animated and { kind = "checkbox", id = "animated", label = text("Animated") },
        layer.depth and { kind = "number", id = "z", label = text("Depth"), hint = text("DepthHint") },
    }
end, {
    open = function(obj, v)
        for i, layer in ipairs(layers) do
            if obj.logic == layer.still or obj.logic == layer.animated then
                v.layer, v.animated = i, obj.logic == layer.animated
            end
        end
    end,
    changed = function(obj, v, ctx, field)
        if field ~= "layer" and field ~= "animated" then return end
        obj.logic = logicOf(v)
        if not (v.animated and layers[v.layer].animated) then obj.anim = "" end
    end,
    moved = function() end,
})

return {
    creationPoint = ofTeam("CreationPoint", true), flag = ofTeam("Flag", true), exit = ofTeam("Exit", true),
    guardPoint = ofTeam("GuardPoint"), wayPoint = ofTeam("WayPoint"), brick = brick, text = helpText, puddle = puddle,
    levelTime = levelTime, ambient = ambient, toobSpikez = spikes, decoration = decoration,
}
