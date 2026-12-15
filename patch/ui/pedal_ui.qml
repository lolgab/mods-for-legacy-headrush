import QtQuick 2.2

// Loaded by the patched BlockDetails.qml in place of the (missing) per-pedal editor of the additive pedals (NAM*,
// Reverb*); picks the page by pedal name. The pages are drawn for the Pedalboard's 720 px editor area and scaled to
// the editor area they get (the MX5's 570 px, the Gigboard's 912 px; exactly 1 on the Pedalboard).
//
// The Pedalboard edits the parameters with the knob tiles under the screen. The MX5 and the Gigboard have none: there
// every stock editor holds the stock ParameterEdit list, which registers with BlockDetails (parametersAreLoaded) so
// that the push encoder can walk the parameters and then the colour picker and Cancel. On those models it goes under
// our page, limited to the parameters the page doesn't replace and showing their real names, and the page drops its
// read-only value boxes.
//
// The page's own buttons (NAM quality, Reverb algorithm) are the stock "module UI" items: BlockDetails is told how many
// there are (subPageLoaded), puts them between the preset selector and the parameters, sets navIndex to the one the
// encoder is on and calls navigationIndexPressed on a push.
Column {
	id: root
	property var blockPage
	property int navIndex: -1
	readonly property int navigationItemsCount: page.item && page.item.navCount !== undefined ? page.item.navCount : 0
	function navigationItem(index) { return null }
	function navigationIndexPressed(index) {
		if (page.item && page.item.navPress !== undefined)
			page.item.navPress(index)
	}

	readonly property real s: width > 0 ? width / 720 : 1
	readonly property bool mini: typeof Evil.isMG01 === "function" && !Evil.isMG01()
	property string pedal: blockPage && blockPage.moduleTypeProp ? blockPage.moduleTypeProp.translator.string : ""
	property string kind: pedal.indexOf("NAM") === 0 ? "nam" : (pedal.indexOf("Reverb") === 0 ? "reverb" : "")
	// the engine's edit parameters are Drive, Level, Tone, Gain, Hi-Cut: NAM keeps Gain (calibration), the Reverb's Gain
	// and Hi-Cut pick the algorithm (buttons on its page)
	readonly property int numParams: kind === "nam" ? 4 : 3
	readonly property var paramNames: kind === "nam" ? ["Model", "Input", "Output", "Calib"] : ["Decay", "Mix", "Damping"]

	Item {
		width: root.width
		height: page.item ? page.item.height * root.s : 0
		Loader {
			id: page
			width: 720
			scale: root.s
			transformOrigin: Item.TopLeft
			source: root.kind === "" ? "" : Qt.resolvedUrl(root.kind + "_ui.qml")
			onLoaded: {
				item.mini = root.mini
				item.blockPage = root.blockPage
			}
		}
		Binding { target: page.item; property: "navIndex"; value: root.navIndex; when: page.status === Loader.Ready }
	}

	Loader {
		id: params
		active: root.mini && root.kind !== "" && !!root.blockPage
		source: "qrc:/Groups/ParameterEdit.qml"
		onLoaded: {
			// as the stock IR editor does: size it and cut the list down (to at most one page first, so that no slot
			// turns into a page button meanwhile); then register with our own walk (below)
			item.width = root.width
			item.height = Evil.isHG04() ? 112 : 180 // two rows of two
			item.overruledNumItems = 4
			item.itemsPerPage = 4
			registerLater.restart()
		}
	}
	// a turn of the event loop later: this can load while the pedal name is still propagating, and a binding read in
	// the middle of that (numParams) can still hold the previous pedal's value
	Timer { id: registerLater; interval: 0; onTriggered: root.register() }

	// The list only hides the slots past overruledNumItems: the encoder would still stop on them (a slot counts when
	// the engine has a parameter there, and the Reverb's 4th is its Gain switch). So BlockDetails gets the list's own
	// functions with those slots treated as empty: turning past the last parameter goes on to the colour picker, and
	// turning back from the colour picker lands on the last parameter.
	function register() {
		var pe = params.item
		if (!pe || !blockPage)
			return
		pe.overruledNumItems = numParams
		blockPage.parametersAreLoaded({
			"items": function () { return pe.getVisibleItemCount() },
			"pe_item": function (i) {
				if (i < numParams)
					return pe.peItemSelected(i)
				if (pe.selectedIndex !== -1 && i > pe.selectedIndex) {
					pe.selectedIndex = pe.valueSelectedIndex = -1
					return pe.itemsPerPage + 1
				}
				return pe.peItemSelected(numParams - 1)
			},
			"pe_press": function (i) { return i < numParams ? pe.peItemPressed(i) : -1 }
		})
		relabel.restart()
	}

	// the faders show the engine's names (Drive, Level, Tone: a Glorious Drive clone's); give them the real ones
	Timer { id: relabel; interval: 50; onTriggered: root.rename(params.item) }
	function rename(it) {
		if (!it)
			return
		if (it.editIndex !== undefined && it.nameProp !== undefined && it.name !== undefined && it.editIndex < paramNames.length)
			it.name = paramNames[it.editIndex]
		if (it.editIndex === 0 && it.nameProp !== undefined && it.valuestring !== undefined && it.unitString !== undefined)
			showModel(it)
		for (var i = 0; i < it.children.length; ++i)
			rename(it.children[i])
		if (it.contentItem)
			rename(it.contentItem)
	}

	// The NAM Model fader's stock text is the redirected Drive prop's, formatted once per value change from whatever
	// name the hook had written into the desc by then (it can name the previous model), cut to ~23 characters and
	// partly upper-cased. Show the number and name nam_ui.qml derives from the live value instead (the same as its MODEL
	// box); the stock text whenever the page has no model (Reverb, or the list not written yet).
	function modelIdx() {
		var p = page.item
		return kind === "nam" && p && p.idx !== undefined && p.idx >= 0 && p.names ? p.idx : -1
	}
	function showModel(it) {
		it.valuestring = Qt.binding(function () {
			var i = root.modelIdx()
			return i >= 0 ? String(i + 1) : (it.prop && it.prop.translator ? it.prop.translator.stringNoUnits : "")
		})
		it.unitString = Qt.binding(function () {
			var i = root.modelIdx()
			return i >= 0 ? page.item.names[i] : (it.prop && it.prop.translator ? it.prop.translator.stringUnits : "")
		})
	}

	// BlockDetails keeps this page when the selected block changes from one additive pedal to another
	onKindChanged: registerLater.restart()

	// the stock subpages report their item count when they get the page, and again when it changes
	function reportNav() {
		if (blockPage)
			blockPage.subPageLoaded(navigationItemsCount)
	}
	onBlockPageChanged: reportNav()
	onNavigationItemsCountChanged: reportNav()
}
