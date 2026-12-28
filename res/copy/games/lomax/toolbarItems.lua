-- What the toolbar buttons are and how the objects they add start out.
local function button(icon, text, logic, prepare)
    return {
        icon = icon,
        caption = "EditObj_Lomax." .. text,
        tooltip = "EditObj_Lomax." .. text,
        create = function(obj)
            obj.logic = logic
            if prepare then prepare(obj) end
        end,
    }
end

return {
    pot = button("Crate", "Pot", "Pots"),
    waker = button("Exclamation", "Waker", "Generator", function(obj) obj.user1 = 96 end),
    music = button("Music", "Music", "Music", function(obj) obj.user1 = 1 end),
    timer = button("Pause", "Timer", "Timer", function(obj) obj.user1 = 60 end),
}
