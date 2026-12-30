-- What the toolbar buttons are and how the objects they add start out: there's one for each category of kinds, and the window
-- of the new object asks for the kind when there are more. Icons are in the toolbar directory.
local kinds = include("kinds")

local items = {}
for _, category in ipairs(kinds.categories) do
    items[category] = {
        caption = "EditObj_Lomax.Category_" .. category,
        create = function(obj, ctx)
            local first, usual
            for _, name in ipairs(category ~= "other" and ctx.logics() or {}) do
                if kinds.categoryOf(name) == category then
                    first = first or name
                    if name:sub(1, 4) == kinds.usual[category] then usual = usual or name end
                end
            end
            if first then kinds.create(obj, usual or first) end -- otherwise the window asks for any kind
        end,
    }
end
return items
