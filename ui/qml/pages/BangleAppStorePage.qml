import QtQuick 2.0
import uk.co.piggz.amazfish 1.0
import "../components"
import "../components/platform"

// The apps of the Bangle.js App Loader. A tap opens the install page with the app; an installed app with another
// version than the App Loader has is shown first, as an update.
PageListPL {
    id: page
    title: qsTr("App store")

    readonly property string baseUrl: "https://banglejs.com/apps/"
    property var allApps: []
    property var installed: ({}) // id: {version, files} from the <id>.info files on the watch
    property bool loading: true
    property bool loadFailed: false
    property string searchText

    placeholderEnabled: appModel.count === 0
    placeholderText: loading ? qsTr("Loading apps...")
                             : (loadFailed ? qsTr("Cannot load the app list") : qsTr("No apps found"))

    headerExtra: Component {
        SearchFieldPL {
            placeholderText: qsTr("Search apps")
            onTextChanged: {
                page.searchText = text;
                fillModel();
            }
        }
    }

    pageMenu: PageMenuPL {
        PageMenuItemPL {
            iconSource: styler.iconRefresh
            text: qsTr("Refresh")
            onClicked: refresh()
        }
    }

    model: ListModel {
        id: appModel
    }

    delegate: ListItemPL {
        contentHeight: styler.themeItemSizeSmall + (styler.themePaddingMedium * 2)

        Column {
            anchors.left: parent.left
            anchors.leftMargin: styler.themeHorizontalPageMargin
            anchors.right: parent.right
            anchors.rightMargin: styler.themeHorizontalPageMargin
            anchors.verticalCenter: parent.verticalCenter

            LabelPL {
                width: parent.width
                text: model.name
                truncMode: truncModes.fade
            }
            LabelPL {
                width: parent.width
                color: styler.themeSecondaryHighlightColor
                font.pixelSize: styler.themeFontSizeSmall
                truncMode: truncModes.fade
                text: {
                    if (model.installedVersion === "") {
                        return model.version;
                    }
                    if (model.installedVersion !== model.version) {
                        return qsTr("Update: %1 to %2").arg(model.installedVersion).arg(model.version);
                    }
                    return qsTr("Installed: %1").arg(model.version);
                }
            }
        }

        onClicked: install(model.index)

        menu: ContextMenuPL {
            enabled: model.installedVersion !== ""

            ContextMenuItemPL {
                iconName: styler.iconDelete
                text: qsTr("Uninstall")
                onClicked: uninstall(model.index)
            }
        }
    }

    Connections {
        target: DaemonInterfaceInstance
        onInformationChanged: {
            if (infoKey === Amazfish.INFO_INSTALLED_APPS) {
                readInstalled(infoValue);
            }
        }
    }

    function readInstalled(text) {
        var list = [];
        try {
            list = JSON.parse(text);
        } catch (e) {
            return;
        }
        var map = {};
        for (var i = 0; i < list.length; i++) {
            if (list[i].id) {
                map[list[i].id] = list[i];
            }
        }
        installed = map;
        fillModel();
    }

    // Installed apps first, updates before the others; then the rest by name
    function fillModel() {
        var search = searchText.toLowerCase();
        var rows = [];
        for (var i = 0; i < allApps.length; i++) {
            var a = allApps[i];
            var text = (a.name + " " + a.id + " " + (a.tags || "")).toLowerCase();
            if (search !== "" && text.indexOf(search) < 0) {
                continue;
            }
            var mine = installed[a.id];
            var installedVersion = mine && mine.version ? mine.version : "";
            var order = installedVersion === "" ? 2 : (installedVersion !== a.version ? 0 : 1);
            rows.push({ "appIndex": i, "name": a.name, "version": a.version || "",
                        "installedVersion": installedVersion, "order": order });
        }
        rows.sort(function(x, y) {
            return x.order !== y.order ? x.order - y.order : x.name.localeCompare(y.name);
        });
        // in place: clearing rebuilt every row on each character, and the search field lost the focus (Ubuntu Touch)
        for (var r = 0; r < rows.length; r++) {
            if (r < appModel.count) {
                appModel.set(r, rows[r]);
            } else {
                appModel.append(rows[r]);
            }
        }
        if (appModel.count > rows.length) {
            appModel.remove(rows.length, appModel.count - rows.length);
        }
    }

    function install(row) {
        var a = allApps[appModel.get(row).appIndex];
        var mine = installed[a.id];
        // an update removes the files of the installed version first, not its data
        var remove = mine && mine.files ? mine.files.split(",") : [];
        var appPackage = { "base": baseUrl, "app": a, "remove": remove };
        app.pages.push(Qt.resolvedUrl("BipFirmwarePage.qml"), {
            "selectedFile": "data:application/json," + encodeURIComponent(JSON.stringify(appPackage)),
            "selectedName": a.name,
            "selectionMade": true
        });
    }

    // As the install page does, without it: erasing files needs no choice and shows no progress worth a page
    function uninstall(row) {
        var a = allApps[appModel.get(row).appIndex];
        var appPackage = { "uninstall": true, "app": installed[a.id] };
        var name = DaemonInterfaceInstance.prepareFirmwareDownload(
                    "data:application/json," + encodeURIComponent(JSON.stringify(appPackage)));
        if (name !== "") {
            DaemonInterfaceInstance.startDownload();
        }
    }

    function loadApps() {
        page.loading = true;
        page.loadFailed = false;
        var http = new XMLHttpRequest();
        http.open("GET", baseUrl + "apps.json", true);
        http.onreadystatechange = function() {
            if (http.readyState !== XMLHttpRequest.DONE) {
                return;
            }
            page.loading = false;
            if (http.status !== 200) {
                console.warn("apps.json:", http.status, http.statusText);
                page.loadFailed = true;
                return;
            }
            var list = [];
            try {
                list = JSON.parse(http.responseText);
            } catch (e) {
                console.warn("apps.json:", e);
                page.loadFailed = true;
                return;
            }
            var apps = [];
            for (var i = 0; i < list.length; i++) {
                if (list[i].supports && list[i].supports.indexOf("BANGLEJS2") >= 0) {
                    apps.push(list[i]);
                }
            }
            allApps = apps;
            fillModel();
        };
        http.send();
    }

    // the app list of banglejs.com and the apps on the watch
    function refresh() {
        loadApps();
        DaemonInterfaceInstance.refreshInformation();
    }

    Component.onCompleted: {
        readInstalled(DaemonInterfaceInstance.information(Amazfish.INFO_INSTALLED_APPS));
        refresh();
    }
}
