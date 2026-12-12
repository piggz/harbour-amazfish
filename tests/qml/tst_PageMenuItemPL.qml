import QtQuick 2.0
import QtTest 1.0
import amazfish.tests 1.0
import "qrc:/qml/components/platform"

Item {
    id: root
    width: 200
    height: 200

    Component {
        id: itemComponent
        PageMenuItemPL {}
    }

    TestCase {
        name: "PageMenuItemPL"

        // Only the Kirigami menu item maps iconName and iconSource to icon.name.
        function init() {
            if (TestResources.flavor !== "kirigami") {
                skip("icon.name is only in the kirigami flavor")
            }
        }

        function test_icon_data() {
            return [
                { tag: "iconName only", iconName: "edit-delete", iconSource: "", expected: "edit-delete" },
                { tag: "iconSource only", iconName: "", iconSource: "document-save", expected: "document-save" },
                { tag: "both, iconSource wins", iconName: "edit-delete", iconSource: "document-save", expected: "document-save" },
                { tag: "neither", iconName: "", iconSource: "", expected: "" }
            ]
        }

        function test_icon(data) {
            var item = itemComponent.createObject(root, { iconName: data.iconName, iconSource: data.iconSource })
            verify(!!item, "Component exists")
            compare(item.icon.name, data.expected)
        }

        function test_iconChangesLater() {
            var item = itemComponent.createObject(root)
            verify(!!item, "Component exists")
            item.iconName = "edit-delete"
            compare(item.icon.name, "edit-delete")
            item.iconSource = "document-save"
            compare(item.icon.name, "document-save")
            item.iconSource = ""
            compare(item.icon.name, "edit-delete")
        }
    }
}
