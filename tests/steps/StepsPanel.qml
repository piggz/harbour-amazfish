import QtQuick 2.6

// click and __steps.item() find an item by its id also inside another file, where the steps cannot see the id.
Rectangle {
    signal buttonClicked

    color: "olive"

    Rectangle {
        id: panelButton
        width: 30
        height: 20
        color: "orange"

        MouseArea {
            anchors.fill: parent
            onClicked: buttonClicked()
        }
    }
}
