import QtQuick 2.0
import QtQuick.Layouts 1.1
import "./platform"

Item {
    id: itm

    property string text: ""
    property string value: ""
    property string iconSource: ""
    property alias contentItem: content.children
    property alias actionItem: action.children
    property int size: pageGrid.prefWidth(this)

    signal clicked()

    Layout.preferredHeight: size
    Layout.preferredWidth: size

    Rectangle {
        id: box
        anchors.fill: parent
        anchors.margins: styler.themePaddingSmall
        // a light tint of the colour of the old tiles
        readonly property color tint: styler.themeSecondaryHighlightColor
        radius: styler.surfaceRadius
        color: Qt.rgba(tint.r, tint.g, tint.b, mouse.pressed ? 0.3 : 0.15)
        border.color: Qt.rgba(tint.r, tint.g, tint.b, 0.3)

        Item {
            visible: itm.iconSource !== ""
            x: styler.themePaddingMedium
            y: styler.themePaddingMedium
            width: Math.round(box.height / 2)
            height: width

            Image {
                id: icon
                anchors.fill: parent
                source: itm.iconSource
                sourceSize.width: width
                sourceSize.height: height
                fillMode: Image.PreserveAspectFit
                visible: false
            }
            // The page icons are half transparent white; two tinted copies make them readable on the box.
            Repeater {
                model: 2
                ColorOverlayPL {
                    anchors.fill: icon
                    source: icon
                    // the dark tint is too dark for the thin lines of the icons on a dark theme
                    color: styler.darkTheme === true ? Qt.lighter(box.tint, 1.6) : box.tint
                    cached: true
                }
            }
        }

        Item {
            id: content
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: labels.top
            anchors.margins: styler.themePaddingSmall
        }

        Column {
            id: labels
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: styler.themePaddingMedium

            LabelPL {
                width: parent.width
                visible: itm.value !== ""
                text: itm.value
                color: styler.themePrimaryColor
                font.pixelSize: styler.themeFontSizeLarge
                font.bold: true
                truncMode: truncModes.fade
            }
            LabelPL {
                id: lbl
                width: parent.width
                text: itm.text
                color: styler.themeSecondaryColor
                font.pixelSize: styler.themeFontSizeSmall
                truncMode: truncModes.elide
            }
        }

        Item {
            id: action
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: styler.themePaddingSmall
            width: children.length ? styler.themeIconSizeMedium : 0
            height: styler.themeIconSizeMedium
            z: 10
        }

        MouseArea {
            id: mouse
            anchors.fill: parent
            onClicked: {
                itm.clicked();
            }
        }
    }
}


