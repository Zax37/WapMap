-- What can lie on the ground or in a treasure chest: the number used by chests, the name of the image after GAME_POWERUPS_
-- and the caption. `timed` items work for a time given in milliseconds.
-- Chests choose one of the treasures from 3A to 3H for number 3, so these have no numbers of their own. Source: maps and the executable of the official demo.
local text = "EditObj_GetMedieval."
local items = {
    { id = 1, image = "TREASURE1", label = "{" .. text .. "Treasure} 1" },
    { id = 2, image = "TREASURE2", label = "{" .. text .. "Treasure} 2" },
    { id = 3, image = "TREASURE3", label = "{" .. text .. "Treasure} 3" },
    { image = "TREASURE3A", label = "{" .. text .. "Treasure} 3A" },
    { image = "TREASURE3B", label = "{" .. text .. "Treasure} 3B" },
    { image = "TREASURE3C", label = "{" .. text .. "Treasure} 3C" },
    { image = "TREASURE3D", label = "{" .. text .. "Treasure} 3D" },
    { image = "TREASURE3E", label = "{" .. text .. "Treasure} 3E" },
    { image = "TREASURE3F", label = "{" .. text .. "Treasure} 3F" },
    { image = "TREASURE3G", label = "{" .. text .. "Treasure} 3G" },
    { image = "TREASURE3H", label = "{" .. text .. "Treasure} 3H" },
    { id = 4, image = "HEALTH1", label = "{" .. text .. "Health} 1" },
    { id = 5, image = "HEALTH2", label = "{" .. text .. "Health} 2" },
    { id = 6, image = "HEALTH3", label = "{" .. text .. "Health} 3" },
    { id = 7, image = "ARMOUR1", label = "{" .. text .. "Armour} 1" },
    { id = 8, image = "ARMOUR2", label = "{" .. text .. "Armour} 2" },
    { id = 9, image = "ARMOUR3", label = "{" .. text .. "Armour} 3" },
    { id = 10, image = "WEAPON1", label = "{" .. text .. "Weapon} 1" },
    { id = 11, image = "WEAPON2", label = "{" .. text .. "Weapon} 2" },
    { id = 12, image = "WEAPON3", label = "{" .. text .. "Weapon} 3" },
    { id = 13, image = "KEY1", label = text .. "BronzeKey" },
    { id = 14, image = "KEY2", label = text .. "SilverKey" },
    { id = 15, image = "KEY3", label = text .. "GoldKey" },
    { id = 16, image = "MAGICSCROLL", label = text .. "MagicScroll" },
    { id = 30, image = "ARTIFACT1", label = text .. "SkeletonKey", timed = true },
    { id = 31, image = "ARTIFACT2", label = "{" .. text .. "Artifact} 2", timed = true },
    { id = 32, image = "ARTIFACT3", label = text .. "Speed", timed = true },
    { id = 33, image = "ARTIFACT4", label = text .. "DeathBlow", timed = true },
    { id = 34, image = "ARTIFACT5", label = text .. "FireShield", timed = true },
    { id = 35, image = "ARTIFACT6", label = text .. "ReflectiveShots", timed = true },
    { id = 36, image = "ARTIFACT7", label = text .. "SuperScroll", timed = true },
    { id = 37, image = "ARTIFACT8", label = text .. "Freak", timed = true },
    { id = 38, image = "ARTIFACT9", label = text .. "Worship", timed = true },
    { id = 39, image = "ARTIFACT10", label = text .. "Ghost", timed = true },
    { id = 50, label = text .. "Thief" },
    { id = 100, curse = true, label = text .. "ReversedControls", timed = true },
    { id = 101, curse = true, label = text .. "DeathLeech", timed = true },
    { id = 102, curse = true, label = text .. "Bishop", timed = true },
    { id = 103, curse = true, label = text .. "Rook", timed = true },
    { id = 104, curse = true, label = text .. "It", timed = true },
    { id = 105, curse = true, label = text .. "CloseAttack", timed = true },
    { id = 106, curse = true, label = "{" .. text .. "Curse} 106", timed = true },
    { id = 107, curse = true, label = text .. "Slowness", timed = true },
}

for _, item in ipairs(items) do
    item.imageSet = item.image and "GAME_POWERUPS_" .. item.image or item.curse and "GAME_CURSEICONS_CURSE" .. item.id
        or "ENEMIES_ROBBERTHIEF_SOUTH_WALK"
    if item.curse and item.id ~= 106 then item.label = "{" .. text .. "Curse}: {" .. item.label .. "}" end
end
return items
