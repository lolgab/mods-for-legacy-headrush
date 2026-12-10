import QtQuick 2.2
import StateMap 1.0
import "config.js" as Config

// Stand-in for Evil's `Evil` context object: the model checks and a state tree whose properties are created on first
// use, with values from `values` (path -> translator fields).
Item {
	property string model: Config.model // mx5 | gigboard | pedalboard
	property var values: Config.values()
	property var cache: ({})
	property Component propComp: Component { QObjProperty {} }

	function isHG04() { return model === "mx5" }
	function isMG01() { return model === "pedalboard" }
	function isHV01() { return false }
	function isRadxa() { return false }
	function showMouseControls() { return false }
	function stompTextSize() { return 20 }
	function blockName(i) { return "" }
	function getScreenColourFromIndex(i) { return Qt.hsla((i % 14) / 14, 0.8, 0.5, 1) }
	property QtObject rigs: QtObject { property string displayName: "TEST RIG"; property bool dirty: false }
	function apiRigs() { return rigs }
	property QtObject setlists: QtObject { property string loadedID: "" }
	function apiSetlists() { return setlists }
	function getP(path) { return getProperty(path) }
	function getProperty(path) {
		if (cache[path] === undefined) {
			var p = propComp.createObject(this, { path: path })
			var v = values[path]
			if (v)
				for (var k in v)
					p.translator[k] = v[k]
			cache[path] = p
		}
		return cache[path]
	}
}
