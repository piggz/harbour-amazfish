import QtQuick 2.0
import "platform"

// Image button over a map or a graph: the symbol on a rounded block in the theme colours
Item {
    id: button

    property alias source: icon.source

    signal clicked

    width: styler.themeItemSizeSmall
    height: width

    Rectangle {
        anchors.fill: parent
        radius: width / 5
        color: styler.blockBg
        opacity: mouseArea.pressed ? 1.0 : 0.85
        border.color: styler.themeHighlightColor
        border.width: 1
    }

    IconPL {
        id: icon

        anchors.fill: parent
        anchors.margins: parent.width / 8
    }

    MouseArea {
        id: mouseArea

        anchors.fill: parent
        onClicked: button.clicked()
    }
}
