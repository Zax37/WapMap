-- What the toolbar buttons are and how the objects they add start out.
local function button(icon, text, logic, imageSet)
    return {
        icon = icon,
        caption = "EditObj_Gruntz." .. text,
        tooltip = "EditObj_Gruntz." .. text,
        create = function(obj)
            obj.logic = logic
            obj.imageSet = imageSet
            placeOnTile(obj)
        end,
    }
end

return {
    grunt = button("Enemy", "Grunt", "GruntStartingPoint", "GAME_WAPWORLDONLY_TRIGGER"),
    pickup = button("PowerUp", "Pickup", "InGameIcon", "GAME_INGAMEICONZ_TOOLZ_BOMBZ"),
    covered = button("Treasure", "Covered", "CoveredPowerup", "GAME_WAPWORLDONLY_TRIGGER"),
    giantRock = button("Crate", "GiantRock", "GiantRock", "GAME_WAPWORLDONLY_ROCK"),
}
