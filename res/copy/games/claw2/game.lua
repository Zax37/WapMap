-- Claw 2 uses Claw's objects.
local game = inherit("claw")

game.name = "Claw 2"
game.wwdGame = 4
game.levelPrefix = nil -- recognized by the extension
game.extension = "wmd"
game.executable = "CLAW2.EXE"
game.transparent = { color = 0xFF0084 }
game.launch = nil
game.toolbar = {} -- never had buttons for adding Claw's objects

return game
