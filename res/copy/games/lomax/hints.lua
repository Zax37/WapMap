-- What the map doesn't show by itself but the game does: what comes out of a pot. The pictures are those of the collected
-- things, from MAIN.json. Source: the code of the game.
local hints = {}

local setName = "POT CONTENTS'"
local imageSet = "GAME_" .. setName

-- The place of each picture is the number of the thing + 1; coins have none, they are counted down from 0.
local contents = {
    { "Items", "HELM" }, { "Items", "UP" }, { "Icons", "EINS" }, { "Icons", "ZWEI" }, { "Icons", "DREI" },
    { "Icons", "VIER" }, { "Icons", "FUNF" }, { "Icons", "SECH" }, { "Items", "COIN" },
}
local coin, mostCoins = #contents, 8
local above, coinStep = -24, 10

-- readFrames(kind) gives the frames of the first motion of a kind.
function hints.addImages(images, main, readFrames)
    local set = {}
    for _, kind in ipairs(main.kinds or {}) do
        for _, motion in ipairs(kind.motions or {}) do
            local name = (motion.name or ""):gsub("%s+$", "")
            for i, content in ipairs(contents) do
                if not set[i] and kind.name == content[1] and name == content[2] then
                    local frames = readFrames({ name = kind.name, motions = { motion } })
                    set[i] = frames and frames[1]
                end
            end
        end
    end
    if next(set) then images[setName] = set end
end

-- Adds what's in the pot to its sprite.
function hints.pot(obj, ctx, sprite)
    local holds = obj.user1
    if not ctx.hasImageSet(imageSet) or holds < -mostCoins or holds >= coin - 1 then return sprite end
    sprite.front = {}
    if holds >= 0 then
        sprite.front[1] = { imageSet = imageSet, frame = holds + 1, y = above }
    else
        for i = 1, -holds do
            sprite.front[i] = { imageSet = imageSet, frame = coin, x = (i - (1 - holds) / 2) * coinStep, y = above }
        end
    end
    return sprite
end

return hints
