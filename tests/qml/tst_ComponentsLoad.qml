import QtQuick 2.0
import QtTest 1.0
import amazfish.tests 1.0

// Compiles every shared and platform component from the app resources.
// A missing module or a removed type (for example QtGraphicalEffects in Qt 6) fails here.
TestCase {
    name: "ComponentsLoad"

    // Known failures for each flavor. When one is fixed, the test reports an unexpected pass; remove it then.
    readonly property var knownFailures: ({
        "kirigami": {
            "Alarm.qml": "needs uk.co.piggz.amazfish, registered in C++ by the app",
            "DownloadDataMenuItem.qml": "needs uk.co.piggz.amazfish, registered in C++ by the app",
            "platform/ClipboardPL.qml": "needs Clipboard, registered in C++ by the app",
            "platform/ExpandingSectionGroupPL.qml": "Spacer is not defined; component not used yet",
            "platform/MenuDrawerPL.qml": "bannerImageSource alias fails with Kirigami 6; component not used yet"
        },
        "silica": {
            "Alarm.qml": "needs uk.co.piggz.amazfish, registered in C++ by the app",
            "DownloadDataMenuItem.qml": "needs uk.co.piggz.amazfish, registered in C++ by the app"
        },
        "uuitk": {
            "Alarm.qml": "needs uk.co.piggz.amazfish, registered in C++ by the app",
            "DownloadDataMenuItem.qml": "needs uk.co.piggz.amazfish, registered in C++ by the app"
        }
    })

    function test_load_data() {
        var rows = []
        for (var i = 0; i < TestResources.componentFiles.length; i++) {
            rows.push({ tag: TestResources.componentFiles[i], file: TestResources.componentFiles[i] })
        }
        return rows
    }

    function test_load(data) {
        var component = Qt.createComponent("qrc:/qml/components/" + data.file)
        var failures = knownFailures[TestResources.flavor]
        if (failures !== undefined && failures[data.file] !== undefined) {
            expectFail(data.tag, failures[data.file])
        }
        compare(component.status, Component.Ready, component.errorString())
    }
}
