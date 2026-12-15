import QtQuick 2.2
import "config.js" as Config

// Opens the (patched) BlockDetails page of one block with mocked engine state, walks it with the push encoder the way
// Evil's C++ page does (set the index, then call navigationIndexChanged / navigationIndexPressed), saves a screenshot
// and prints one "RESULT {json}" line for run.py to check. `Evil` is MockEvil.qml, published by launcher.cpp.
Item {
	id: root
	width: Config.model === "mx5" ? 800 : 1280
	height: Config.model === "mx5" ? 480 : 800

	// globals of the stock main.qml that the pages use
	Item { id: touchWrapper; property int globaListItemTextSize: Evil.isHG04() ? 24 : 38 }
	QtObject { id: mainConfig; property int pressAndHoldDuration: 400; property bool keyboardOnTop: false }
	property QtObject pageCtrl: QtObject { function showPage(p) {} }
	property QtObject allRigs: QtObject { property bool signalChainFocused: false; property bool moveBlockMode: false }

	CppPage { id: cpp }
	property var page: null
	property var out: ({})

	Component.onCompleted: {
		var c = Qt.createComponent(Config.qrc + "Pages/BlockDetails.qml")
		if (c.status !== Component.Ready) {
			console.log("RESULT " + JSON.stringify({ error: c.errorString() }))
			Qt.quit()
			return
		}
		page = c.createObject(root, { width: root.width, height: root.height, visible: false, cppPage: cpp })
		page.show() // as the page controller does: the editor Loader only loads while the page is visible
		settle.start()
	}

	Timer { id: settle; interval: 800; onTriggered: root.check() }

	// the names (and value texts) on the parameter list's tiles that are shown, by slot
	function slotsOf(it) {
		if (!it)
			return
		if (it.editIndex !== undefined && it.nameProp !== undefined && it.visible) {
			out.slots[it.editIndex] = it.name
			if (it.valuestring !== undefined)
				out.values[it.editIndex] = it.valuestring + " " + it.unitString
		}
		for (var i = 0; i < it.children.length; ++i)
			slotsOf(it.children[i])
	}

	// our pedal page inside pedal_ui.qml (the item with the encoder hooks)
	function pageItem(it) {
		if (!it)
			return null
		if (it.navPress !== undefined && it.navCount !== undefined)
			return it
		for (var i = 0; i < it.children.length; ++i) {
			var r = pageItem(it.children[i])
			if (r)
				return r
		}
		return null
	}

	function turnTo(i) {
		page.cppPage.navigationIndex = i
		page.navigationIndexChanged(i)
	}

	function check() {
		var p = page, cpp = page.cppPage
		var sub = p.subPage
		out.ours = !!(sub && sub.kind !== undefined) // pedal_ui.qml
		out.subPageLoaded = !!sub
		out.paramItemsCount = p.paramItemsCount === undefined ? null : p.paramItemsCount
		out.navIndex_Preset = p.navIndex_Preset
		out.navIndex_Color = p.navIndex_Color
		out.navIndex_Cancel = p.navIndex_Cancel
		out.navigationMax = cpp.navigationMax
		// knob: one step at a time from the preset selector to the end, as far as the C++ side lets it go
		var walk = []
		// the Pedalboard edits parameters with its knob tiles: its page has no parameter list to walk
		if (typeof p.navigationIndexChanged === "function") {
			var i = p.navIndex_Preset
			for (var n = 0; n < 30 && i <= cpp.navigationMax; ++n) {
				turnTo(i)
				var at = cpp.navigationIndex
				var tag = at === p.navIndex_Color ? "colour" : at === p.navIndex_Cancel ? "cancel" : at === p.navIndex_Preset ? "preset"
					: p.modUIHasItems && at >= p.modUINavigationMin && at <= p.modUINavigationMax ? "ui" + (at - p.modUINavigationMin)
					: (at >= p.modParamNavigationMin && at <= p.modParamNavigationMax ? "param" + (at - p.modParamNavigationMin) : "nav" + at)
				if (walk.length === 0 || walk[walk.length - 1] !== tag)
					walk.push(tag)
				i = Math.max(i, at) + 1
			}
			// one step back from the colour picker
			turnTo(p.navIndex_Color)
			turnTo(p.navIndex_Color - 1)
			out.backFromColour = cpp.navigationIndex - p.modParamNavigationMin
			// press every parameter: the C++ side is told which parameter the encoder now edits
			cpp.log = []
			for (var k = p.modParamNavigationMin; p.paramItemsCount > 0 && k <= p.modParamNavigationMax; ++k) {
				turnTo(k)
				p.navigationIndexPressed(cpp.navigationIndex)
				p.navigationIndexPressed(cpp.navigationIndex) // second press releases it
			}
			turnTo(p.navIndex_Color)
			p.navigationIndexPressed(p.navIndex_Color)
			out.presses = cpp.log
			// press every button of our page (NAM quality, Reverb algorithm) and read back what it chose; the button
			// the encoder is on must be the one drawn as selected
			out.ui = []
			var pg = pageItem(p.subPage)
			for (var u = p.modUINavigationMin; p.modUIHasItems && u <= p.modUINavigationMax; ++u) {
				turnTo(u)
				p.navigationIndexPressed(cpp.navigationIndex)
				out.ui.push({ nav: pg ? pg.navIndex : null,
					chose: !pg ? null : pg.algo !== undefined ? pg.algo : pg.trigger.replace(/.*-(\w+)\.png.*/, "$1") })
			}
		}
		out.walk = walk
		out.slots = []
		out.values = []
		slotsOf(p.subPage)
		page.cppPage.navigationIndex = p.navIndex_Preset
		root.grabToImage(function (r) {
			r.saveToFile(Config.shot)
			console.log("RESULT " + JSON.stringify(out))
			Qt.quit()
		})
	}
}
