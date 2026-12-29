-- Shows the editor one brush of a level at a time. Each brush lives in its own Lua state and has the same interface as a
-- file in the brush directory.
return function(level, index, game, number)
    local brush = include(level)[index]
    if not brush then return end -- without gameID the editor knows that there are no more brushes
    gameID, levelID, layerName = game, number, brush.layer
    brushName, brushName_PL, brushIcon = brush.name, brush.name_PL, brush.icon
    enableSettings = brush.settings and 1 or 0
    cbInitSettings, cbBrushPlaced = brush.settings, brush.placed
end
