-- "Easy edit" windows. For each editor:
--   open(obj, v, ctx)     prepares the object and fills v, the values of the fields,
--   layout(obj, v, ctx)   returns the fields to show; called again after every change,
--   changed(obj, v, ctx, field)  reacts to a change right away, so that it's visible on the map,
--   save(obj, v, ctx)     stores the values in the object,
--   next(obj, v, ctx)     prepares the values for another object placed after this one.
--
-- Editors that aren't here yet: pathElevator, elevator, decoration, text. Until then they are still built into WapMap.
include("editorHelpers")

local editors = {}
local files = {
    "editorsPlatforms", "editorsPickups", "editorsContainers", "editorsHazards", "editorsEnemy", "editorsSound",
    "editorsOther"
}
for _, file in ipairs(files) do
    for name, editor in pairs(include(file)) do editors[name] = editor end
end
return editors
