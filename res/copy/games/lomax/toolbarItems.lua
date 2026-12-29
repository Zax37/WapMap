-- What the toolbar buttons are and how the objects they add start out. Icons are in the toolbar
-- directory.
local function button(text, logic, prepare)
    return {
        caption = "EditObj_Lomax." .. text,
        create = function(obj)
            obj.logic = logic
            if prepare then prepare(obj) end
        end,
    }
end

return {
    pot = button("Pot", "Pots"),
    waker = button("Waker", "Generator", function(obj) obj.user1 = 96 end),
    music = button("Music", "Music", function(obj) obj.user1 = 1 end),
    timer = button("Timer", "Timer", function(obj) obj.user1 = 60 end),
    other = button("Other", ""), -- its window asks for the kind
}
