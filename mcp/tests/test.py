"""Runs the server like an agent does: test.py path/to/wapmap-mcp path/to/res/copy"""
import json
import os
import shutil
import struct
import sys
import tempfile
import zlib
from pathlib import Path

from client import Client, Failed, VERSION

program, data = sys.argv[1:3]
work = Path(tempfile.mkdtemp(prefix="wapmap-mcp-")).resolve()


def start(*arguments, settings="missing.cfg"):
    return Client(program, "--data", data, "--settings", (work / settings).as_posix(), *arguments)


def fails(text, tool, *arguments, **named):
    try:
        tool(*arguments, **named)
    except Failed as error:
        assert text in str(error), error
        return str(error)
    raise AssertionError(f"should have failed with {text!r}")


def pixels(png):
    """Rows of (r, g, b) from the only kind of PNG that the server makes."""
    assert png[:8] == b"\x89PNG\r\n\x1a\n"
    position, packed = 8, b""
    while position < len(png):
        size, kind = struct.unpack(">I4s", png[position:position + 8])
        content = png[position + 8:position + 8 + size]
        assert zlib.crc32(kind + content) == struct.unpack(">I", png[position + 8 + size:position + 12 + size])[0]
        if kind == b"IHDR":
            width, height, depth, color = struct.unpack(">IIBB", content[:10])
            assert (depth, color) == (8, 2)
        if kind == b"IDAT":
            packed += content
        position += 12 + size
    raw, rows = zlib.decompress(packed), []
    for y in range(height):
        line = raw[y * (width * 3 + 1):(y + 1) * (width * 3 + 1)]
        assert line[0] == 1
        row, last = [], (0, 0, 0)
        for x in range(width):
            last = tuple((line[1 + x * 3 + i] + last[i]) & 255 for i in range(3))
            row.append(last)
        rows.append(row)
    return rows


def protocol():
    with start() as c:
        # the current version: every request stands on its own
        found = c.request("server/discover")["result"]
        assert found["supportedVersions"] == [VERSION] and found["resultType"] == "complete"
        assert found["ttlMs"] > 0 and found["cacheScope"] == "public" and "save_map" in found["instructions"]
        assert found["_meta"]["io.modelcontextprotocol/serverInfo"]["name"] == "wapmap"
        tools = c.request("tools/list")["result"]["tools"]
        assert tools == c.request("tools/list")["result"]["tools"]
        for tool in tools:
            schema = tool["inputSchema"]
            assert schema["type"] == "object" and schema["additionalProperties"] is False
            assert set(schema.get("required", [])) <= set(schema["properties"]), tool["name"]
            assert tool["description"] and "readOnlyHint" in tool["annotations"]
        wrong = c.raw(json.dumps({"jsonrpc": "2.0", "id": "a", "method": "tools/list", "params": {
            "_meta": {"io.modelcontextprotocol/protocolVersion": "1900-01-01"}}}))
        assert wrong["error"]["code"] == -32022 and wrong["error"]["data"]["supported"] == [VERSION]

        # the ones before it: a handshake first
        hello = c.request("initialize", {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {}}, stateless=False)["result"]
        assert hello["protocolVersion"] == "2025-06-18" and hello["serverInfo"]["name"] == "wapmap"
        assert c.request("initialize", {"protocolVersion": "2000-01-01"}, stateless=False)["result"]["protocolVersion"] == "2025-11-25"
        c.process.stdin.write(b'{"jsonrpc":"2.0","method":"notifications/initialized"}\n')  # no answer
        assert c.request("ping", stateless=False)["result"] == {}
        assert "resultType" not in c.request("tools/list", stateless=False)["result"]

        assert c.raw("{nonsense")["error"]["code"] == -32700
        assert c.raw("5")["error"]["code"] == -32600
        assert c.request("no/such")["error"]["code"] == -32601
        assert c.request("tools/call", {"name": "no_such"})["error"]["code"] == -32602
        assert "unknown argument" in fails("\"mpa\"", c, "open_map", mpa="x")
        fails("\"map\" is required", c, "open_map")
        fails("has to be of type", c, "list_objects", map="x", limit="many")
        fails("can't be more than", c, "render_map", map="x", maxSize=100000)
    assert c.code == 0


def files():
    map = (work / "files" / "level.wwd").as_posix()
    Path(map).parent.mkdir()
    with start() as c:
        # The maps that come with the editor stay the same, except for the date.
        for original in sorted(Path(data, "games/claw/templates").glob("*.wwd")):
            copy = (work / original.name).as_posix()
            Path(copy).write_bytes(original.read_bytes())
            c("save_map", map=copy)
            before, after = original.read_bytes(), Path(copy).read_bytes()
            assert before[:0x90] == after[:0x90] and before[0xD0:] == after[0xD0:], original.name
            assert Path(copy + ".bak").read_bytes() == before
            c("close_map", map=copy)

        fails("there is no file", c, "open_map", map=map)
        made = c("new_map", map=map, game="claw", level="3", columns=30, rows=20, name="Test")  # a number as a text
        assert (made["game"], made["level"], made["unsavedChanges"]) == ("claw", 3, True)
        assert not os.path.exists(map)
        fails("unsaved changes", c, "close_map", map=map)
        c("save_map", map=map)
        assert not c("open_map", map=map)["unsavedChanges"]

        # What the editor keeps at the end of the file has to stay.
        def number(value):
            return struct.pack("<i", value)
        blocks = b"\x02" + number(16) + number(40) + b"0.6\0" + number(1) + b"1.0\0\x03" + number(9) + number(1) + b"\x01" + number(320)
        size = 9 + 9 + len(blocks) + 9 + 10
        extra = b"<wm_meta>\x00" + number(4) + number(size) + blocks + b"\x01" + number(4) + number(size) + b"</wm_meta>"
        assert len(extra) == size
        with open(map, "ab") as file:
            file.write(extra)
        os.utime(map, (1, 1))
        c("set_tiles", map=map, column=0, row=0, rows=[[5, 6]])
        c("save_map", map=map)
        assert Path(map).read_bytes().endswith(extra)

        # Another program changes the file.
        with start() as other:
            other("set_tiles", map=map, column=0, row=0, rows=[[7]])
            other("save_map", map=map)
        os.utime(map, (2, 2))
        assert c("get_tiles", map=map, area=[0, 0, 2, 1])["rows"] == [[7, 6]]  # no changes here, so it's read again
        c("set_tiles", map=map, column=0, row=0, rows=[[8]])
        changed = Path(map).read_bytes()
        Path(map).write_bytes(changed[:0x10] + b"Other\0" + changed[0x16:])
        fails("another program has changed", c, "save_map", map=map)
        c("save_map", map=map, overwrite=True)

        second = map.replace("level", "second")
        assert c("save_map", map=map, saveAs=second)["saved"] == second
        assert [entry["path"] for entry in c("list_maps")["open"]] == [second]
        assert c("list_maps", directory=str(Path(map).parent))["files"] == [map, second]
        fails("already exists", c, "save_map", map=second, saveAs=map)
        fails("has to end with .wwd", c, "save_map", map=second, saveAs=(work / "x.exe").as_posix())
        fails("no directory", c, "save_map", map=second, saveAs=(work / "none" / "x.wwd").as_posix())

        broken = work / "broken.wwd"
        whole = Path(map).read_bytes()
        for content in (b"", b"text", whole[:1000], whole[:3000], whole[:1524] + b"\0" * 500):
            broken.write_bytes(content)
            fails("can't open", c, "open_map", map=str(broken))
    settings = work / "polish.cfg"
    settings.write_text("[WapMap]\nLanguage=Polski\nKeepBackups=2\n")
    with start(settings="polish.cfg") as c:
        c("set_map_properties", map=map, name="Zażółć")
        c("save_map", map=map)
        c("set_map_properties", map=map, author="ktoś")
        c("save_map", map=map)
        assert Path(map).read_bytes()[0x10:0x17] == "Zażółć".encode("cp1250") + b"\0"
        assert os.path.exists(map + ".bak2") and not os.path.exists(map + ".bak3")
        fails("can't be written", c, "set_map_properties", map=map, name="日本")
        fails("can't be longer", c, "set_map_properties", map=map, name="a" * 65)


def tiles():
    map = (work / "tiles.wwd").as_posix()
    with start() as c:
        c("new_map", map=map, game="claw", level=1, columns=10, rows=8)
        rows = [[y * 10 + x for x in range(10)] for y in range(8)]
        c("set_tiles", map=map, column=0, row=0, rows=rows)
        assert c("get_tiles", map=map)["rows"] == rows
        c("set_tiles", map=map, column=2, row=1, rows=[[None, -1], [-2, 32767]])
        assert c("get_tiles", map=map, area=[2, 1, 2, 2])["rows"] == [[12, -1], [-2, 32767]]
        fails("only 10 columns", c, "set_tiles", map=map, column=9, row=0, rows=[[1, 1]])
        assert c("get_tiles", map=map, area=[9, 0, 1, 1])["rows"] == [[9]]  # nothing was changed
        fails("doesn't fit", c, "get_tiles", map=map, area=[5, 5, 6, 1])
        assert c("fill_tiles", map=map, area=[0, 4, 10, 4], pattern=[[1, 2], [3, None]])["changedTiles"] == 30
        assert c("get_tiles", map=map, area=[0, 5, 4, 1])["rows"] == [[3, 51, 3, 53]]
        c("fill_tiles", map=map, tile=9, onlyReplace=[1, 2])
        assert c("find_tiles", map=map, tiles=[1, 2])["found"] == 0
        assert c("find_tiles", map=map, tiles=[32767])["columnRow"] == [[3, 2]]
        counts = c("find_tiles", map=map)
        assert [9, 23] in counts["tileAndCount"], counts
        c("copy_tiles", map=map, area=[0, 0, 9, 1], column=1, row=0)  # over itself
        assert c("get_tiles", map=map, area=[0, 0, 10, 1])["rows"] == [[0, 0, 9, 9, 3, 4, 5, 6, 7, 8]]
        assert "nothing has changed" in c("fill_tiles", map=map, area=[0, 0, 1, 1], tile=0)["note"]

        before = c("get_tiles", map=map)["rows"]
        assert c("undo", map=map, steps=100)["undoLeft"] == 0
        assert c("find_tiles", map=map)["tileAndCount"] == [[-1, 80]]
        c("redo", map=map, steps=100)
        assert c("get_tiles", map=map)["rows"] == before

        # New rows and columns on each side, with everything in its place.
        c("set_map_properties", map=map, start=[70, 80])
        c("add_objects", map=map, objects=[{"x": 100, "y": 200, "fields": {"logic": "Officer", "minX": 50, "maxX": 300}}])
        c("resize_plane", map=map, left=2, top=3, right=1, bottom=1)
        after = c("get_tiles", map=map)["rows"]
        assert after == [[-1] * 13] * 3 + [[-1, -1] + row + [-1] for row in before] + [[-1] * 13]
        assert c("open_map", map=map)["start"] == [70 + 128, 80 + 192]
        thing = c("list_objects", map=map, fields=["all"])["objects"][0]
        assert (thing["x"], thing["y"], thing["minX"], thing["maxX"]) == (228, 392, 178, 428) and "minY" not in thing
        c("resize_plane", map=map, left=-2, top=-3, right=-1, bottom=-1)
        assert c("get_tiles", map=map)["rows"] == before
        fails("nothing would be left", c, "resize_plane", map=map, left=-10, right=11)

        c("add_plane", map=map, name="Sky", columns=4, rows=2, tileSets=["BACK"], movement=[50, 50], z=-500, flags=["wrapX"])
        c("fill_tiles", map=map, plane="Sky", tile=1)
        fails("another plane", c, "set_plane", map=map, plane="Sky", name="Action")
        fails("main plane", c, "delete_plane", map=map, plane="Action")
        c("set_plane", map=map, plane="Sky", flags=["noDraw"], fillColor=7)
        c("save_map", map=map)
        c("close_map", map=map)
        sky = c("open_map", map=map)["planes"][3]
        assert (sky["name"], sky["flags"], sky["fillColor"], sky["z"], sky["movement"]) == ("Sky", ["noDraw"], 7, -500, [50, 50])
        assert c("get_tiles", map=map, plane=3)["rows"] == [[1] * 4] * 2
        c("delete_plane", map=map, plane="Sky")

        c("set_tile_attributes", map=map, tiles=[5, 1000], attribute="solid")
        c("set_tile_attributes", map=map, tiles=[6], attribute="clear", inside="ground", rectangle=[0, 10, 63, 20])
        mask = [[(x + y) % 3 for x in range(16)] for y in range(16)]
        c("set_tile_attributes", map=map, tiles=[7], mask=mask)
        fails("power of 2", c, "set_tile_attributes", map=map, tiles=[7], mask=mask[:3])
        fails("inside the tile", c, "set_tile_attributes", map=map, tiles=[7], attribute=0, inside=1, rectangle=[0, 0, 64, 1])
        c("save_map", map=map)
        c("close_map", map=map)
        groups = c("get_tile_attributes", map=map, tiles=[5, 6, 1000])["groups"]
        assert groups == [{"tiles": "5, 1000", "attribute": "solid"}, {"tiles": "6", "attribute": "clear", "inside": "ground", "rectangle": [0, 10, 63, 20]}]
        assert c("get_tile_attributes", map=map, tiles=[7])["groups"][0]["mask"] == mask


def objects():
    map = (work / "objects.wwd").as_posix()
    with start() as c:
        c("new_map", map=map, game="claw", level=1, columns=50, rows=50)
        for game in c("list_games")["games"]:
            for level in range(1, game["levels"] + 1):
                about = c("describe_game", game=game["id"], level=level)
                assert "scriptMessages" not in about and about["logics"], about
                for kind in about["kinds"]:
                    assert kind["name"]
                    one = c("describe_game", game=game["id"], level=level, kind=kind["kind"])
                    assert "scriptMessages" not in one, one
        # Every kind can be added without any more information, or it says what is missing.
        for kind in c("describe_game", map=map)["kinds"]:
            try:
                c("add_objects", map=map, objects=[{"kind": kind["kind"], "x": 1000, "y": 1000}])
            except Failed as error:
                assert "give right values" in str(error), error
        c("undo", map=map, steps=100)

        added = c("add_objects", map=map, objects=[
            {"kind": "enemy", "x": 600, "y": 900, "form": {"area": [500, 800, 900, 960], "type": "Officer"}},
            {"kind": "elevator", "x": 1500, "y": 600, "form": {"speedX": 50, "distanceX": 300, "direction": "UpRight"}, "fields": {"z": 5}},
            {"x": 10, "y": 20, "fields": {"logic": "FrontCandy", "imageSet": "LEVEL_X", "drawFlags": ["mirror"], "hitRect": [1, 2, 3, 4], "user3": 7}},
        ])["added"]
        enemy, elevator, candy = (entry["id"] for entry in added)
        listed = c("list_objects", map=map, fields=["all"])["objects"]
        assert listed[0]["logic"] == "Officer" and [listed[0][key] for key in ("minX", "minY", "maxX", "maxY")] == [500, 800, 900, 960]
        assert (listed[1]["maxX"], listed[1]["minY"], listed[1]["direction"], listed[1]["z"]) == (1800, 300, 3, 5)
        assert (listed[2]["drawFlags"], listed[2]["hitRect"], listed[2]["user3"]) == (["mirror"], [1, 2, 3, 4], 7)

        # The form of an object on the map has its values, and changing one leaves the others.
        form = {field["id"]: field.get("value") for field in c("get_object", map=map, id=elevator)["form"]["fields"]}
        assert (form["distanceX"], form["speedX"], form["direction"]) == (300, 50, 3)
        c("update_objects", map=map, changes=[{"ids": [elevator], "form": {"distanceX": 400}}])
        assert c("list_objects", map=map, ids=[elevator], fields=["maxX", "speedX"])["objects"][0].items() >= {"maxX": 1900, "speedX": 50}.items()
        c("update_objects", map=map, changes=[{"ids": [enemy, candy], "fields": {"score": 3}}])

        c("move_objects", map=map, ids=[enemy], dx=100, dy=-50)
        moved = c("list_objects", map=map, ids=[enemy], fields=["all"])["objects"][0]
        assert [moved[key] for key in ("x", "y", "minX", "minY", "maxX", "maxY", "score")] == [700, 850, 600, 750, 1000, 910, 3]
        copy = c("add_objects", map=map, objects=[{"copyOf": enemy, "x": 800, "y": 850}])["added"][0]["id"]
        assert copy != enemy and c("list_objects", map=map, ids=[copy], fields=["minX"])["objects"][0]["minX"] == 700

        # A mistake in one of them cancels everything.
        before = c("list_objects", map=map, fields=["all"])
        text = fails("objects[1]", c, "add_objects", map=map, objects=[{"kind": "treasure", "x": 1, "y": 1}, {"kind": "elevator", "x": 1, "y": 1, "form": {"direction": "Sideways"}}])
        assert "UpLeft" in text
        fails("form has no field \"wings\"", c, "add_objects", map=map, objects=[{"kind": "enemy", "x": 1, "y": 1, "form": {"wings": 2}}])
        fails("no kind \"dragon\"", c, "add_objects", map=map, objects=[{"kind": "dragon", "x": 1, "y": 1}])
        fails("no field \"wings\"", c, "update_objects", map=map, changes=[{"ids": [enemy], "fields": {"wings": 2}}])
        fails("whole number", c, "update_objects", map=map, changes=[{"ids": [enemy], "fields": {"x": 1.5}}])
        fails("another object has the id", c, "update_objects", map=map, changes=[{"ids": [enemy], "fields": {"id": copy}}])
        fails("no object with the id 77", c, "delete_objects", map=map, ids=[enemy, 77])
        assert c("list_objects", map=map, fields=["all"]) == before

        assert c("list_objects", map=map, logic="officer")["found"] == 2
        assert c("list_objects", map=map, type="elevator")["found"] == 1
        assert c("list_objects", map=map, area=[690, 840, 20, 20])["found"] == 1
        page = c("list_objects", map=map, limit=1, offset=1)
        assert page["found"] == 4 and page["objects"][0]["id"] == elevator and "offset 2" in page["next"]
        c("delete_objects", map=map, ids=[copy, candy])

        found = c("validate_map", map=map)
        assert not found["errors"] and any("levelEnd" in warning["problem"] for warning in found["warnings"])
        c("add_objects", map=map, objects=[{"kind": "levelEnd", "x": 100, "y": 100}, {"x": -5, "y": 0, "fields": {"logic": "Nonsense"}}])
        problems = " ".join(warning["problem"] for warning in c("validate_map", map=map)["warnings"])
        assert "outside of the map" in problems and "logic that the game doesn't have" in problems and "levelEnd" not in problems

        c("save_map", map=map)
        kept = c("list_objects", map=map, fields=["all"])
        c("close_map", map=map)
        assert c("list_objects", map=map, fields=["all"]) == kept


def links():
    map = (work / "links.wwd").as_posix()
    with start() as c:
        c("new_map", map=map, game="gruntz", level=1, columns=20, rows=20)
        triggers = lambda: [o["moveRect"] for o in c("list_objects", map=map, logic="TileTrigger", fields=["moveRect"])["objects"]]
        first, second = (o["id"] for o in c("add_objects", map=map, objects=[{"kind": "trigger", "x": 48, "y": 48}, {"kind": "trigger", "x": 80, "y": 48}])["added"])
        switch = c("add_objects", map=map, objects=[{"kind": "switch", "x": 48, "y": 80, "form": {"switchesBy": [first]}}])["added"][0]["id"]
        assert triggers() == [[switch, 0, 0, 0], [0, 0, 0, 0]], triggers()
        field = c("get_object", map=map, id=first)["form"]["fields"][0]
        assert (field["id"], field["kind"], field["value"], field["slots"]) == ("switches", "links", [switch], 24), field
        c("update_objects", map=map, changes=[{"ids": [switch], "form": {"switchesBy": [second]}}, {"ids": [first], "form": {"points": 5}}])
        assert triggers() == [[0, 0, 0, 0], [switch, 0, 0, 0]], triggers()
        fails(f"object {second} can't be in", c, "update_objects", map=map, changes=[{"ids": [first], "form": {"switches": [second]}}])
        fails("no object with the id 77", c, "update_objects", map=map, changes=[{"ids": [first], "form": {"switches": [77]}}])
        c("delete_objects", map=map, ids=[switch])
        assert triggers() == [[0, 0, 0, 0], [0, 0, 0, 0]], triggers()
        c("close_map", map=map, discard=True)

        # Original maps repeat ids: a powerup before the switch gets the id of the switch.
        c("new_map", map=map, game="gruntz", level=1, columns=20, rows=20, overwrite=True)
        powerup, switch = (o["id"] for o in c("add_objects", map=map, objects=[{"fields": {"logic": "CoveredPowerup"}, "x": 48, "y": 80},
                                                                               {"kind": "switch", "x": 80, "y": 80}])["added"])
        first = c("add_objects", map=map, objects=[{"kind": "trigger", "x": 48, "y": 48, "form": {"switches": [switch]}}])["added"][0]["id"]
        c("save_map", map=map)
        c("close_map", map=map)
        data = bytearray((work / "links.wwd").read_bytes())
        size, _, flags = struct.unpack_from("<III", data)
        body = zlib.decompress(data[size:]) if flags & 2 else bytes(data[size:])
        old = struct.pack("<III", powerup, 0, len("CoveredPowerup"))
        assert body.count(old) == 1
        body = body.replace(old, struct.pack("<III", switch, 0, len("CoveredPowerup")))
        (work / "links.wwd").write_bytes(data[:size] + (zlib.compress(body) if flags & 2 else body))
        c("open_map", map=map)
        fails("more than one object", c, "delete_objects", map=map, ids=[switch])
        c("update_objects", map=map, changes=[{"ids": [first], "form": {"switches": [switch], "points": 5}}])
        assert c("set_map_properties", map=map, renumberDuplicates=True)["renumbered"] == 1
        objects = {o["logic"]: o["id"] for o in c("list_objects", map=map)["objects"]}
        assert objects["TileTriggerSwitch"] == switch and objects["CoveredPowerup"] not in (switch, first), objects
        c("delete_objects", map=map, ids=[objects["CoveredPowerup"]])
        assert triggers() == [[switch, 0, 0, 0]], triggers()
        c("close_map", map=map, discard=True)


def pictures():
    """A little game: one tile, one image, in its Assets directory."""
    game = work / "game" / "Assets"
    colors = [(0, 0, 0), (250, 10, 20), (10, 250, 20), (252, 2, 132)] + [(i, i, i) for i in range(4, 256)]

    def image(path, width, height, rows, offset=(0, 0)):
        path = game / path
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(struct.pack("<8i", 0, 0, width, height, *offset, 0, 0) + b"".join(bytes(row) for row in rows))

    image("LEVEL1/TILES/ACTION/005.PID", 64, 64, [[1] * 64] * 64)
    image("LEVEL1/TILES/BACK/001.PID", 64, 64, [[4] * 64] * 64)
    image("LEVEL1/IMAGES/THING/FRAME002.PID", 10, 6, [[2] * 5 + [0] * 5] * 6, offset=(3, 0))
    palette = game / "LEVEL1/PALETTES/MAIN.PAL"
    palette.parent.mkdir(parents=True)
    palette.write_bytes(bytes(value for color in colors for value in color))
    sound = game / "LEVEL1/SOUNDS/ROPE/SWING.WAV"
    sound.parent.mkdir(parents=True)
    sound.write_bytes(b"RIFF")

    map = (work / "pictures.wwd").as_posix()
    custom = work / "pictures" / "IMAGES" / "MINE"
    custom.mkdir(parents=True)
    (custom / "1.PID").write_bytes((game / "LEVEL1/IMAGES/THING/FRAME002.PID").read_bytes())
    with start("--game", f"claw={game.parent}") as c:
        c("new_map", map=map, game="claw", level=1, columns=10, rows=10)
        assert c("list_assets", map=map, kind="images")["images"] == [
            {"name": "CUSTOM_MINE", "count": 1, "numbers": [1, 1]}, {"name": "LEVEL_THING", "count": 1, "numbers": [2, 2]}]
        assert c("list_assets", map=map, kind="sounds")["sounds"] == ["LEVEL_ROPE_SWING"]
        c("set_map_properties", map=map, start=[600, 600])
        assert "no picture" in c("set_tiles", map=map, column=0, row=0, rows=[[5, 9]])["warning"]
        c("add_objects", map=map, objects=[
            {"x": 200, "y": 100, "fields": {"logic": "FrontCandy", "imageSet": "LEVEL_THING"}},
            {"x": 200, "y": 110, "fields": {"logic": "FrontCandy", "imageSet": "LEVEL_THING", "drawFlags": ["mirror"]}}])
        view = pixels(c.picture("render_map", map=map, area=[0, 0, 5, 5], plane="Action"))
        assert len(view) == len(view[0]) == 320
        assert view[10][10] == colors[1] and view[10][63] == colors[1] and view[10][64] != colors[1]
        # The hot spot is 3 pixels to the left of the center, so the image begins 2 pixels before the object. Index 0 is transparent.
        empty = view[100][190]
        assert [view[100][x] == colors[2] for x in range(196, 206)] == [False] * 2 + [True] * 5 + [False] * 3, view[100][196:206]
        assert [view[110][x] == colors[2] for x in range(190, 206)] == [False] * 7 + [True] * 5 + [False] * 4, view[110][190:206]
        assert view[96][198] == empty and view[97][198] == colors[2] and view[102][198] == colors[2] and view[103][198] == empty

        small = pixels(c.picture("render_map", map=map, maxSize=100, grid=True, objectIds=True, attributes=True, tileNumbers=True, details=[1, 2]))
        assert (len(small), len(small[0])) == (100, 100)
        sheet = c.picture("view_assets", map=map, kind="tiles", set="ACTION")
        assert any(colors[1] in row for row in pixels(sheet))
        assert any(colors[2] in row for row in pixels(c.picture("view_assets", map=map, kind="images", filter="thing")))
        fails("no set", c, "view_assets", map=map, kind="tiles", set="NONE")
        assert "tiles without a picture" in json.dumps(c("validate_map", map=map))
    with start() as c:
        c("open_map", map=(work / "tiles.wwd").as_posix())
        fails("weren't found", c, "view_assets", map=(work / "tiles.wwd").as_posix(), kind="tiles")
        assert len(pixels(c.picture("render_map", map=(work / "tiles.wwd").as_posix()))) > 100


def brushes():
    map = (work / "brushes.wwd").as_posix()
    with start() as c:
        used = 0
        for level in range(1, 15):
            c("new_map", map=map, game="claw", level=level, columns=30, rows=30)
            listed = c("list_brushes", map=map)
            assert "scriptMessages" not in listed, listed
            for brush in listed["brushes"]:
                painted = c("apply_brush", map=map, brush=brush["name"], areas=[[8, 8, 6, 4]])
                used += painted.get("changedTiles", 0) > 0
                c("apply_brush", map=map, brush=brush["name"], path=[[0, 0], [29, 29], [0, 29]])
                for label, setting in brush.get("settings", {}).items():
                    value = setting["options"][-1] if "options" in setting else setting.get("to", True)
                    c("apply_brush", map=map, brush=brush["file"] if brush["file"][0] == "c" else brush["name"], path=[[20, 20]], settings={label: value})
                    if "to" in setting:
                        fails("from 1 to 10", c, "apply_brush", map=map, brush=brush["name"], path=[[20, 20]], settings={label: 11})
            fails("no brush", c, "apply_brush", map=map, brush="Nonsense", path=[[1, 1]])
            c("close_map", map=map, discard=True)
        assert used > 20, used

        # A plane that repeats still has edges: nothing is painted on the other side and a brush doesn't look for them without end.
        c("new_map", map=map, game="claw", level=1, columns=30, rows=30)
        c("set_plane", map=map, plane="Action", flags=["main", "wrapX", "wrapY"])
        for brush in c("list_brushes", map=map)["brushes"]:
            c("apply_brush", map=map, brush=brush["name"], areas=[[20, 10, 6, 4]])
            c("apply_brush", map=map, brush=brush["name"], path=[[29, 10], [29, 29]])
        assert all(row[0] == -1 for row in c("get_tiles", map=map)["rows"])
        c("close_map", map=map, discard=True)

        # A moving bridge of Gruntz comes with an object on each tile, and the eraser takes them away.
        c("new_map", map=map, game="gruntz", level=1, columns=30, rows=30)
        c("fill_tiles", map=map, area=[0, 0, 30, 30], tile=1)
        for brush in c("list_brushes", map=map)["brushes"]:
            c("apply_brush", map=map, brush=brush["name"], areas=[[20, 20, 4, 4]])
        c("apply_brush", map=map, brush="Water", areas=[[5, 5, 8, 4]])
        c("apply_brush", map=map, brush="Moving bridge", areas=[[8, 5, 1, 4]])
        triggers = c("list_objects", map=map, logic="TileTrigger", fields=["all"])["objects"]
        assert len(triggers) == 4 and all(one["damage"] == 2000 for one in triggers), triggers
        c("apply_brush", map=map, brush="Eraser", areas=[[5, 5, 8, 4]])
        assert "TileTrigger" not in str(c("list_objects", map=map))
        c("close_map", map=map, discard=True)

        # Brushes of Lomax are found by the name of the set of tiles.
        room = {"layers": [{"type": "tiles", "name": "Action", "main": True, "wrapX": True, "tileSize": [16, 16],
                            "tileSets": ["ED-tiles-1"], "tiles": [[-1] * 60 for _ in range(30)], "objects": []}]}
        island = work / "ED.map.json"
        island.write_text(json.dumps({"format": "map", "version": 2, "game": "lomax", "name": "ED", "tiles": {}, "rooms": [room]}))
        map = island.as_posix()
        names = [brush["name"] for brush in c("list_brushes", map=map)["brushes"]]
        assert "Ground" in names and "Horns" in names, names
        # One island comes from an area as well as from a path, whose places can be far from each other. A click puts something on it.
        for where in {"areas": [[10, 15, 31, 1]]}, {"path": [[10, 15], [40, 15]]}:
            c("apply_brush", map=map, brush="Ground", **where)
            rows = c("get_tiles", map=map)["rows"]
            assert all(rows[y][x] != -1 for y in (15, 16) for x in range(10, 41)), (where, rows[13:18])
            assert c("apply_brush", map=map, brush="Horns", areas=[[25, 14, 1, 1]])["changedTiles"] > 0
            c("apply_brush", map=map, brush="Eraser", areas=[[0, 0, 60, 30]])
            assert all(tile == -1 for row in c("get_tiles", map=map)["rows"] for tile in row)
        # Ground goes down and up with the path.
        c("apply_brush", map=map, brush="Ground", path=[[5, 10], [25, 18], [45, 10]])
        rows = c("get_tiles", map=map)["rows"]
        tops = [min((y for y in range(30) if rows[y][x] != -1), default=99) for x in range(5, 46)]
        assert max(tops) < 99 and tops[20] >= min(tops[0], tops[40]) + 5, tops


for test in (protocol, files, tiles, objects, links, pictures, brushes):
    test()
    print(test.__name__, "ok", flush=True)
shutil.rmtree(work)
