import QtQuick 2.0
import "../components"
import "../components/platform"

PagePL {
    id: page
    title: qsTr("Install File")

    property string selectedFile: qsTr("None")
    property string selectedName // shown instead of selectedFile, e.g. an app of the Bangle.js app store
    property string fileVersion
    property bool selectionMade: false

    Column {
        id: column
        width: parent.width
        anchors.top: parent.top
        anchors.margins: styler.themePaddingMedium
        spacing: styler.themePaddingLarge

        LabelPL {
            width: parent.width
            text: qsTr("Select a file to install.");
        }

        ValueButtonPL {
            label: qsTr("Choose File")
            value: selectedName ? selectedName : (selectedFile ? selectedFile : qsTr("None"))
            onClicked:{
                var dialog = app.pages.push(Qt.resolvedUrl("../components/platform/FileSelectorPL.qml"),
                                                        {"nameFilters": [ '*.*' ]});
                            dialog.selected.connect(function() {
                                page.selectedFile = dialog.selectedFilepath;
                                page.selectedName = "";
                                page.selectionMade = true;
                                fileVersion = DaemonInterfaceInstance.prepareFirmwareDownload(page.selectedFile);
                            });

            }
            enabled: DaemonInterfaceInstance.connectionState === "authenticated"
        }

        LabelPL {
            id: lblVersion
            width: parent.width
            text: qsTr("File type/version: ") + fileVersion;
        }

        ButtonPL {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Send file")
            enabled: selectionMade && DaemonInterfaceInstance.connectionState === "authenticated"
            onClicked: {
                if (!DaemonInterfaceInstance.startDownload()) {
                    fileVersion = qsTr("File not supported on this device");
                }
            }
        }

        //ProgressBar {
        //    id: progress
        //    width: parent.width
        //    minimumValue: 0
        //    maximumValue: 100
        //    value: 0
        //}

        LabelPL {
            id: lblPercent
            width: parent.width
            text: "0%"
            horizontalAlignment: Text.AlignHCenter
        }
    }


    Component {
        id: filePickerPage
        FileSelectorPL {
            nameFilters: [ '*.*' ]
            onSelected: {

            }
        }
    }

    Connections {
        target: DaemonInterfaceInstance
        onDownloadProgress: {
            //progress.value = percent;
            lblPercent.text = percent + "%";
        }
    }

    // a page that opens this one with a file chosen already
    Component.onCompleted: {
        if (selectionMade) {
            fileVersion = DaemonInterfaceInstance.prepareFirmwareDownload(selectedFile);
        }
    }
}
