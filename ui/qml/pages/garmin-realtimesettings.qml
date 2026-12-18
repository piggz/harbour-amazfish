import QtQuick 2.0
import uk.co.piggz.amazfish 1.0
import "../components"
import "../components/platform"

PagePL {
    id: garminrealtimesettings
    title: qsTr("Garmin realtime settings")
    property bool _ready: false

    Column {
        id: column
        width: parent.width
        anchors.top: parent.top
        anchors.margins: styler.themePaddingMedium
        spacing: styler.themePaddingLarge

        SectionHeaderPL {
            text: qsTr("Protocol Settings")
        }
        TextSwitchPL {
            id: chkDownloadData
            width: parent.width
            text: qsTr("Save downloaded activity files")
        }
        TextSwitchPL {
            id: chkKeepData
            width: parent.width
            text: qsTr("Keep downloaded activity files on device")
        }
        TextSwitchPL {
            id: chkPreferMLR
            width: parent.width
            text: qsTr("Use Multilik Reliable Protocol")
        }
        ButtonPL {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Save Settings")
            onClicked: {
                saveSettings();
                app.pages.pop();
            }
        }
    }


    Component.onCompleted: {
        var settings = DaemonInterfaceInstance.supportedRealtimeItems()
        //chkDownloadData.checked =  DaemonInterfaceInstance.supportedConfigItems()["DownloadData"]
        //chkKeepData.checked = DaemonInterfaceInstance.supportedConfigItems()["KeepDataOnDevice"]
        //chkPreferMLR.checked = DaemonInterfaceInstance.supportedConfigItems()["PreferReliable"]
        chkDownloadData.checked =  settings["DownloadData"]
        chkKeepData.checked = settings["KeepDataOnDevice"]
        chkPreferMLR.checked = settings["PreferReliable"]

        _ready = true;
      }

    function saveSettings() {
        var newSettings = {}
        newSettings["DownloadData"] = chkDownloadData.checked
        newSettings["KeepDataOnDevice"] = chkKeepData.checked
        newSettings["PreferReliable"] = chkPreferMLR.checked
        DaemonInterfaceInstance.saveConfigItems(newSettings)
    }

}
