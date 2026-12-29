import QtQuick 2.0
import "./platform"

// Rounded card with a title that holds one chart. No backdrop blur: it is too slow on Qt 5.6.
Rectangle {
    id: card

    property string title: ""
    property string info: "" // short text on the right of the title
    default property alias content: column.data

    signal clicked

    width: parent ? parent.width : 0
    height: column.height + 2 * styler.themePaddingLarge
    radius: styler.surfaceRadius
    color: cardMouse.pressed ? styler.surfacePressedColor : styler.surfaceColor
    border.color: styler.surfaceBorderColor

    MouseArea {
        id: cardMouse
        anchors.fill: parent
        onClicked: card.clicked()
    }

    Column {
        id: column
        x: styler.themePaddingLarge
        y: styler.themePaddingLarge
        width: card.width - 2 * x
        spacing: styler.themePaddingMedium

        Item {
            width: parent.width
            height: Math.max(lblTitle.height, lblInfo.height)

            LabelPL {
                id: lblTitle
                anchors.left: parent.left
                anchors.right: lblInfo.left
                anchors.rightMargin: styler.themePaddingMedium
                text: card.title
                color: styler.themeSecondaryHighlightColor
                font.pixelSize: styler.themeFontSizeExtraSmall
                font.bold: true
                font.letterSpacing: 1
                truncMode: truncModes.fade
            }

            LabelPL {
                id: lblInfo
                anchors.right: parent.right
                text: card.info
                color: styler.themeSecondaryColor
                font.pixelSize: styler.themeFontSizeExtraSmall
            }
        }
    }
}
