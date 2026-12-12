import QtQuick 2.2

// Stand-in for the C++ page behind an EvilPage (`cppPage`). The push encoder moves `navigationIndex` within
// [0, navigationMax]; the calls the page makes are logged for run.py.
QtObject {
	property var log: []
	property int navigationIndex: 0
	property int navigationMax: -1
	property bool nameActive: false
	property bool colorActive: true
	property bool hasPageMenu: true
	function updateNavigationIndex(i) { navigationIndex = i }
	function updateNavigation(max) { navigationMax = max }
	function editParameter(i) { log.push("editParameter " + i) }
	function focusColor() { log.push("focusColor") }
	function focusName() { log.push("focusName") }
	function clickItem(item) { log.push("clickItem") }
	function goBack() { log.push("goBack") }
	function keyEvent(k, m, t, r, c) { return false }
	function beforeShow() {}
	function afterShow() {}
	function beforeHide() {}
	function afterHide() {}
	function showPageMenu() {}
	function savePreset() {}
	function showPresetSelector(x) {}
	function showBlockTypeSelector(x, i) {}
	function deleteConfirmed() {}
	function saveModuleState(s) {}
	function restoreModuleState(s) {}
}
