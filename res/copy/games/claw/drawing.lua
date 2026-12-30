-- What is drawn on the map for a selected object, and the items inside of it.

local transparent = 0xBBFFFFFF

local function rectIsEmpty(r)
    return r.x1 == 0 or r.y1 == 0 or r.x2 == 0 or r.y2 == 0
end

-- An area is unbounded on an axis where both edges are the same.
function areaOf(r, options)
    if r.x1 == r.x2 and r.y1 == r.y2 then return nil end
    local area = { kind = "area", x1 = r.x1, y1 = r.y1, x2 = r.x2, y2 = r.y2 }
    if r.x1 == r.x2 then area.x1, area.x2 = 0, 0 end
    if r.y1 == r.y2 then area.y1, area.y2 = 0, 0 end
    for key, value in pairs(options or {}) do area[key] = value end
    return area
end

-- The area kept in minX, minY, maxX and maxY. WapMap draws it by itself for objects without an overlay.
function boundsOf(obj)
    return areaOf({ x1 = obj.minX, y1 = obj.minY, x2 = obj.maxX, y2 = obj.maxY })
end

local function clawAt(x, y)
    return { kind = "image", imageSet = "CLAW", frame = 401, x1 = x, y1 = y, color = transparent }
end

function warpOverlay(obj)
    return {
        boundsOf(obj) or false,
        clawAt(obj.speedX, obj.speedY),
        {
            kind = "text", text = "EditObj_Warp.SpawnPos", values = { obj.speedX, obj.speedY }, x1 = obj.speedX,
            y1 = obj.speedY, nextToImage = true
        },
    }
end

local soundTriggerSizes = {
    { "Tiny", 16, 16 }, { "Small", 32, 32 }, { "Big", 128, 128 }, { "Huge", 256, 256 }, { "Wide", 100, 32 },
    { "Tall", 32, 100 }
}

function soundTriggerOverlay(obj)
    local width, height = 64, 64
    for _, size in ipairs(soundTriggerSizes) do
        if obj.logic:find(size[1], 1, true) then
            width, height = size[2], size[3]
            break
        end
    end
    return { { kind = "area", x1 = obj.x - width, y1 = obj.y - height, x2 = obj.x + width, y2 = obj.y + height } }
end

function ambientOverlay(obj)
    local areas = {}
    local first = { x1 = obj.minX, y1 = obj.minY, x2 = obj.maxX, y2 = obj.maxY }
    if not rectIsEmpty(first) then areas[#areas + 1] = first end
    if not rectIsEmpty(obj.attackRect) then areas[#areas + 1] = obj.attackRect end
    if #areas == 2 then
        areas[1].color, areas[1].text = 0xAAFF0000, "EditObj_Dialog.SoundRect_1"
        areas[2].color, areas[2].text = 0xAA00FF00, "EditObj_Dialog.SoundRect_2"
    end
    for _, area in ipairs(areas) do area.kind = "area" end
    return areas
end

function spotAmbientOverlay(obj, ctx)
    return {
        areaOf({
            x1 = math.max(0, obj.x - 640), y1 = math.max(0, obj.y - 640),
            x2 = math.min(ctx.planeWidth, obj.x + 640), y2 = math.min(ctx.planeHeight, obj.y + 640)
        })
    }
end

function springboardOverlay(obj, ctx)
    local height = obj.maxY == 0 and 450 or obj.maxY
    local top = obj.y - height
    return {
        { kind = "area", x1 = 0, y1 = top, x2 = 0, y2 = 0, fill = false },
        { kind = "arrow", x1 = obj.x, y1 = ctx.bounds.y1, x2 = obj.x, y2 = top },
        {
            kind = "text", x1 = obj.x, y1 = top, text = "EditObj_SpringBoard.OverlayValue", values = { height },
            centered = true, offsetY = -20
        },
    }
end

-- Items an object drops. "all" reads further than the powerup field, up to the first gap if stopAtGap is set. Warps do
-- nothing with noWarps.
function contents(options)
    return function(obj)
        local result = { unusable = options.noWarps and { warpItem } or {} }
        local function add(id)
            id = findItem(id)
            if not id then return false end
            result[#result + 1] = id
            return true
        end
        if options.boss then add(31) end
        if obj.powerup == 0 and options.default then
            add(options.default)
        else
            add(obj.powerup)
            if options.needsPowerup and obj.powerup == 0 then return result end
        end
        if options.all then
            for _, r in ipairs({ obj.userRect1, obj.userRect2 }) do
                for _, id in ipairs({ r.x1, r.y1, r.x2, r.y2 }) do
                    if not add(id) and options.stopAtGap then return result end
                end
            end
        end
        return result
    end
end

-- The crabs of the same level as the nest; the map's own nests have those of its base level.
function crabOf(nest)
    return splitName(nest.imageSet) == "CUSTOM" and "LEVEL_HERMITCRAB" or besides(nest.imageSet, "HERMITCRAB")
end

local carriedByCrabs = contents({ needsPowerup = true, all = true, stopAtGap = true })

function crabNestContents(obj)
    local result = carriedByCrabs(obj)
    result.imageSet, result.count = crabOf(obj), obj.user1 == 0 and 3 or obj.user1
    return result
end

local allContents = contents({ all = true })
local firstItem = contents({})

local function dropsWarp(obj)
    local items = obj.logic == "HermitCrab" and firstItem(obj) or allContents(obj)
    return hasItem(items, warpItem)
end

local function destinationText(name, obj, offsetY)
    return {
        kind = "text", text = "EditObj_Enemy." .. name, values = { obj.speedX, obj.speedY }, x1 = obj.speedX,
        y1 = obj.speedY, nextToImage = true, offsetX = 15, offsetY = offsetY
    }
end

-- Where a warp dropped by the object leads. The editor shows it by itself.
function contentsOverlay(obj, ctx)
    local result = { boundsOf(obj) or false }
    if ctx.editing or obj.speedX == 0 or obj.speedY == 0 or not dropsWarp(obj) then return result end
    result[2] = clawAt(obj.speedX, obj.speedY)
    result[3] = destinationText("WarpDest", obj)
    return result
end

-- Bosses drop the end of the level, in the same place as the warp.
function bossOverlay(obj, ctx)
    local result = { boundsOf(obj) or false }
    if ctx.editing or obj.speedX == 0 or obj.speedY == 0 then return result end
    local warp = dropsWarp(obj)
    result[2] = warp and clawAt(obj.speedX, obj.speedY)
    result[3] = {
        kind = "image", imageSet = endsWithMapPiece(ctx.level) and "GAME_MAPPIECE" or "LEVEL_GEM", x1 = obj.speedX,
        y1 = obj.speedY, color = transparent
    }
    result[4] = destinationText("GemDest", obj)
    result[5] = warp and destinationText("WarpDest", obj, 15)
    return result
end

-- A rat is drawn with its cannon.
function punkRat(obj, ctx)
    local mirrored = hasFlag(obj.drawFlags, flags.draw.mirror)
    local inverted = hasFlag(obj.drawFlags, flags.draw.invert)
    local cannon = besides(obj.imageSet, "CANNON")
    return {
        x = mirrored and -24 * ctx.hotX or 0,
        behind = { { imageSet = ctx.hasImageSet(cannon) and cannon or "LEVEL_CANNON", x = mirrored and 2 * ctx.hotX + 2 or -3, y = 15 } },
        margin = { x1 = -34, y1 = 0, x2 = 15, y2 = 46 - (inverted and 2 * ctx.hotY or 0) },
    }
end
