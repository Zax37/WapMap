-- "Easy edit" windows. For each editor:
--   open(obj, v, ctx)     prepares the object and fills v, the values of the fields,
--   layout(obj, v, ctx)   returns the fields to show; called again after every change,
--   changed(obj, v, ctx, field)  reacts to a change right away, so that it's visible on the map,
--   save(obj, v, ctx)     stores the values in the object,
--   next(obj, v, ctx)     prepares the values for another object placed after this one.
--   moved(obj, v, ctx)    the object was dragged by ctx.movedX, ctx.movedY,
--   others(obj, v, ctx)   more objects to put on the map, as lists of what differs from the edited one,
--   overlay(obj, v, ctx)  what to draw on the map instead of the usual overlay of the object,
--   single                true when there's no "add next" button.
include("editorHelpers")

local editors = {}
local files = {
    "editorsPlatforms", "editorsPickups", "editorsContainers", "editorsHazards", "editorsEnemy", "editorsSound",
    "editorsOther", "editorsElevators", "editorsDecorations"
}
for _, file in ipairs(files) do
    for name, editor in pairs(include(file)) do editors[name] = editor end
end
return editors
