import QtQuick 2.0
import uk.co.piggz.amazfish 1.0
import "../components"
import "../components/platform"

PagePL {
    id: garminsettings
    title: qsTr("Garmin settings")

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
            checked: AmazfishConfig.deviceGarminDownloadData
            text: qsTr("Save downloaded activity files")
        }
        TextSwitchPL {
            id: chkKeepData
            width: parent.width
            checked: AmazfishConfig.deviceGarminKeepDataOnDevice
            text: qsTr("Keep downloaded activity files on device")
        }
        TextSwitchPL {
            id: chkPreferMLR
            width: parent.width
            checked: AmazfishConfig.deviceGarminPreferReliable
            text: qsTr("Use Multi-Link Reliable protocol")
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

    function saveSettings() {
        AmazfishConfig.deviceGarminDownloadData = chkDownloadData.checked;
        AmazfishConfig.deviceGarminKeepDataOnDevice = chkKeepData.checked;
        AmazfishConfig.deviceGarminPreferReliable = chkPreferMLR.checked;
    }
}
