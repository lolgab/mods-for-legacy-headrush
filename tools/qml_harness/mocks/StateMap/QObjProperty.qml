import QtQuick 2.2

// Stand-in for Evil's state-tree property: a path and a translator with the fields the pages read.
QtObject {
	property string path
	property QtObject translator: QtObject {
		property string string: ""
		property int index: 0
		property bool state: false
		property real unnormalized: 0
		property real value: 0
		property bool editable: true
		property string valueType: ""
		property var entries: []
		property int numEntries: 0
		property real defaultValue: 0
		property real maximum: 1
		property string stringNoUnits: string
		property string stringUnits: ""
		property int slot: 0
		function setValue(v) { value = v }
		function incValue() {}
		function decValue() {}
		function setCurrentIdxByUser(i) { index = i }
	}
}
