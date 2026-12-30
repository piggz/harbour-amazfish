import "../components/"
import "../components/platform"
import "../tools/JSTools.js" as JSTools
import "../components/Translation.js" as T
import "../components/ActivityIcons.js" as I
import MapboxMap 1.0
import QtPositioning 5.3
import QtQuick 2.0
import QtQuick.Layouts 1.1
import uk.co.piggz.amazfish 1.0

PagePL {
    // array that holds the points

    id: page

    property int activityId
    property string date: ""
    property string duration: ""
    property var location: ""
    property string starttime: ""
    property string kindstring: ""
    property string activitytitle: ""
    property string tcx: ""
    property string rawGpx: ""
    property bool bMapMaximized: false
    property bool hasMap: (Math.abs(location[0]) > 1e-9 || Math.abs(location[1]) > 1e-9)
    property bool hasAltitude: false
    property bool showAltitude: false
    property alias loader: trackLoader

    function addActivityToMap() {
        var trackPointsTemporary = [];
        //Go through array with track data points
        for (var i = 0; i < JSTools.trackPointsAt.length; i++) {
            //add this track point to temporary array. This will be used for drawing the track line
            trackPointsTemporary.push(JSTools.trackPointsAt[i]);
        }
        //This is the actialy activity route
        //vTrackLinePoints = decode(activity.map.polyline);
        map.addSourceLine("linesrc", trackPointsTemporary, "line");
        map.addLayer("line", {
            "type": "line",
            "source": "linesrc"
        });
        map.setLayoutProperty("line", "line-join", "round");
        map.setLayoutProperty("line", "line-cap", "round");
        map.setPaintProperty("line", "line-color", "red");
        map.setPaintProperty("line", "line-width", 2);
        map.fitView(trackPointsTemporary);
    }

    function fillAltitudeProfile() {
        var points = [];
        var minAltitude = 0;
        var maxAltitude = 0;
        for (var i = 0; i < JSTools.arrayDataPoints.length; i++) {
            var elevation = JSTools.arrayDataPoints[i]["elevation"];
            // TrackLoader gives 0 for a point without altitude
            if (elevation === 0) {
                continue;
            }
            if (points.length === 0 || elevation < minAltitude) {
                minAltitude = elevation;
            }
            if (points.length === 0 || elevation > maxAltitude) {
                maxAltitude = elevation;
            }
            points.push({ "x": JSTools.arrayDataPoints[i]["distance"], "y": elevation });
        }
        if (points.length < 2 || points[points.length - 1].x <= 0) {
            hasAltitude = false;
            return;
        }

        // 5 m below and above, so that a flat track looks flat
        altitudeGraph.minY = Math.floor(minAltitude - 5);
        altitudeGraph.maxY = Math.ceil(maxAltitude + 5);
        altitudeGraph.setPoints(points);
        hasAltitude = true;
    }

    function decode(encoded) {
        var points = [];
        var index = 0, len = encoded.length;
        var lat = 0, lng = 0;
        while (index < len) {
            var b, shift = 0, result = 0;
            do {
                b = encoded.charAt(index++).charCodeAt(0) - 63; //finds ascii                                                                                    //and substract it by 63
                result |= (b & 31) << shift;
                shift += 5;
            } while (b >= 32)
            var dlat = ((result & 1) != 0 ? ~(result >> 1) : (result >> 1));
            lat += dlat;
            shift = 0;
            result = 0;
            do {
                b = encoded.charAt(index++).charCodeAt(0) - 63;
                result |= (b & 31) << shift;
                shift += 5;
            } while (b >= 32)
            var dlng = ((result & 1) != 0 ? ~(result >> 1) : (result >> 1));
            lng += dlng;
            points.push(QtPositioning.coordinate((lat / 100000), (lng / 100000)));
        }
        return points;
    }

    function positionString(lat, lon, alt) {
        var positionstring;
        if (Math.abs(lat) < 1e-9 && Math.abs(lon) < 1e-9)
            positionstring = "---";
        else if (alt < -1000)
            positionstring = qsTr("%1°; %2°").arg(lat.toFixed(3).toLocaleString()).arg(lon.toFixed(3).toLocaleString());
        else
            positionstring = qsTr("%1°; %2°; %3m").arg(lat.toFixed(3).toLocaleString()).arg(lon.toFixed(3).toLocaleString()).arg(alt.toLocaleString());

        console.log("location: " + lat + ", " + lon + ", " + alt + " ---> " + positionstring);

        return positionstring;
    }



    function update() {
        loader.loadString(tcx);
    }

    title: activitytitle

    Item {
        id: pageItem

        width: parent.width
        anchors.top: parent.top
        anchors.margins: styler.themePaddingMedium
        height: Math.max(app.height, listView.y + listView.height)

        GridLayout {
            id: grid

            // the maximized altitude profile has no background of its own
            visible: !bMapMaximized
            columns: 2
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: styler.themePaddingLarge
            Layout.preferredHeight: page.height * 0.66

            IconPL {
                id: workoutImage

                Layout.rowSpan: 3
                Layout.preferredWidth: styler.themeItemSizeLarge
                Layout.preferredHeight: styler.themeItemSizeLarge
                Layout.alignment: Qt.AlignLeft
                iconSource: styler.activityIconPrefix + "icon-m-" + I.activityIcon(kindstring) + styler.customIconSuffix
                MouseArea {
                    anchors.fill: parent;
                    onClicked: {
                        var activityPage = app.pages.push(Qt.resolvedUrl("SportsActivityKindPage.qml"), {
                            "kindstring": kindstring
                        })
                        activityPage.onAccepted.connect(function() {
                            console.log("Accepted " + activityPage.kindstring + " " + activityId)
                            kindstring = activityPage.kindstring;
                            SportsModel.setKind(activityId, activityPage.kindstring );
                            SportsModel.update();
                        })
                    }
                }

            }

            LabelPL {
                id: dateLabel

                text: qsTr("Start: %1 %2").arg(date).arg(starttime)
            }

            LabelPL {
                id: durationLabel

                text: qsTr("Duration: %1").arg(duration)
            }

            LabelPL {
                id: locationLabel

                text: qsTr("Location: %1").arg(positionString(location[0], location[1], location[2]))
            }

            LabelPL {
                id: dataLabel

                Layout.rowSpan: 2
                text: qsTr("Data:")
            }

        }

        ListViewPL {
            id: listView

            width: parent.width
            // without the map and the profile, the whole list is shown and the page scrolls
            height: (hasMap || hasAltitude) ? app.height / 3 : contentHeight
            interactive: hasMap || hasAltitude
            visible: !bMapMaximized
            clip: true
            anchors.top: grid.bottom
            anchors.margins: styler.themePaddingLarge
            model: SportsMeta

            delegate: ListItemPL {
                id: listItem

                height: keyLabel.height + styler.themePaddingMedium

                LabelPL {
                    id: keyLabel

                    width: (page.width - (2 * styler.themePaddingLarge)) / 2
                    anchors.topMargin: styler.themePaddingMedium
                    anchors.left: parent.left
                    anchors.leftMargin: styler.themePaddingMedium
                    text: T.translateSportKey(key)
                    truncMode: truncModes.elide
                }

                LabelPL {
                    id: valueLabel

                    width: (page.width - (2 * styler.themePaddingLarge)) / 2
                    anchors.top: parent.top
                    anchors.left: keyLabel.right
                    anchors.leftMargin: styler.themePaddingMedium
                    text: value + " " + T.translateSportUnit(unit)
                }

            }

        }

        // The area below the list shows the map or the altitude profile; a button switches between them.
        Item {
            id: altitudeArea

            // no top margin here: the map button stays where the altitude button is on the map
            anchors.top: bMapMaximized ? pageItem.top : listView.bottom
            anchors.left: pageItem.left
            anchors.right: pageItem.right
            anchors.bottom: pageItem.bottom
            visible: hasAltitude && (showAltitude || !hasMap)

            GraphData {
                id: altitudeGraph

                anchors.top: parent.top
                anchors.topMargin: styler.themePaddingLarge
                graphTitle: qsTr("Altitude")
                graphHeight: altitudeArea.height - 3 * styler.themeItemSizeSmall - styler.themePaddingLarge
                axisX.grid: 2
                axisY.units: T.translateSportUnit("meters")
                showAverage: true
                valueConverter: function(value) {
                    return value.toFixed(0);
                }
                xLabelConverter: function(value) {
                    return qsTr("%1 km").arg((value / 1000).toFixed(1));
                }
            }

            MapButton {
                id: mapButton

                anchors.right: parent.right
                anchors.rightMargin: 2 * styler.themePaddingSmall + width
                anchors.top: parent.top
                anchors.topMargin: styler.themePaddingSmall
                width: parent.width / 10
                height: parent.width / 10
                visible: hasMap
                source: "../pics/map_btn_map.png"
                onClicked: showAltitude = false
            }

            MapButton {
                anchors.right: parent.right
                anchors.rightMargin: styler.themePaddingSmall
                anchors.top: parent.top
                anchors.topMargin: styler.themePaddingSmall
                width: parent.width / 10
                height: parent.width / 10
                source: bMapMaximized ? "../pics/map_btn_min.png" : "../pics/map_btn_max.png"
                onClicked: bMapMaximized = !bMapMaximized
            }
        }

        MapboxMap {
            //height: bMapMaximized ? page.height : (page.height - (listView.y + listView.height))

            id: map

            width: pageItem.width
            anchors.top: bMapMaximized ? pageItem.top : listView.bottom
            anchors.left: pageItem.left
            anchors.right: pageItem.right
            anchors.bottom: pageItem.bottom
            center: QtPositioning.coordinate(51.9854, 9.2743)
            zoomLevel: 8
            minimumZoomLevel: 0
            maximumZoomLevel: 20
            pixelRatio: 3
            accessToken: "pk.eyJ1IjoiamRyZXNjaGVyIiwiYSI6ImNqYmVta256YTJsdjUzMm1yOXU0cmxibGoifQ.JiMiONJkWdr0mVIjajIFZQ"
            cacheDatabaseDefaultPath: true
            styleUrl: "mapbox://styles/mapbox/outdoors-v11"
            visible: hasMap && !(hasAltitude && showAltitude)

            MapButton {
                id: centerButton

                anchors.left: parent.left
                anchors.leftMargin: styler.themePaddingSmall
                anchors.top: parent.top
                anchors.topMargin: styler.themePaddingSmall
                width: parent.width / 10
                height: parent.width / 10
                visible: true
                z: 200
                source: "../pics/map_btn_center.png"

                onClicked: {
                    console.log("centerButton pressed");
                    var trackPointsTemporary = [];
                    //Go through array with track data points
                    for (var i = 0; i < JSTools.trackPointsAt.length; i++) {
                        //add this track point to temporary array. This will be used for drawing the track line
                        trackPointsTemporary.push(JSTools.trackPointsAt[i]);
                    }
                    map.fitView(trackPointsTemporary);
                }
            }

            MapButton {
                id: minmaxButton

                anchors.right: parent.right
                anchors.rightMargin: styler.themePaddingSmall
                anchors.top: parent.top
                anchors.topMargin: styler.themePaddingSmall
                width: parent.width / 10
                height: parent.width / 10
                visible: true
                z: 200
                source: bMapMaximized ? "../pics/map_btn_min.png" : "../pics/map_btn_max.png"

                onClicked: {
                    console.log("minmaxButton pressed");
                    bMapMaximized = !bMapMaximized;
                }
            }

            MapButton {
                id: altitudeButton

                anchors.right: minmaxButton.left
                anchors.rightMargin: styler.themePaddingSmall
                anchors.top: parent.top
                anchors.topMargin: styler.themePaddingSmall
                width: parent.width / 10
                height: parent.width / 10
                visible: hasAltitude
                z: 200
                source: "../pics/map_btn_altitude.png"

                onClicked: showAltitude = true
            }

            MapboxMapGestureArea {
                id: mouseArea

                map: map
                activeClickedGeo: true
                activeDoubleClickedGeo: true
                activePressAndHoldGeo: false
                onDoubleClicked: {
                    //console.log("onDoubleClicked: " + mouse)
                    map.setZoomLevel(map.zoomLevel + 1, Qt.point(mouse.x, mouse.y));
                }
                onDoubleClickedGeo: {
                    //console.log("onDoubleClickedGeo: " + geocoordinate);
                    map.center = geocoordinate;
                }
            }

            Behavior on height {
                NumberAnimation {
                    duration: 150
                }

            }

        }

        TrackLoader {
            id: trackLoader

            onTrackChanged: {
                //console.log("JSTools.arrayDataPoints.length: " + JSTools.arrayDataPoints.length.toString());

                var trackLength = trackLoader.trackPointCount();
                var pauseLength = trackLoader.pausePositionsCount();
                var iLastProperHeartRate = 0;
                JSTools.arrayDataPoints = [];
                JSTools.trackPointsAt = [];
                JSTools.trackPausePointsTemporary = [];
                for (var i = 0; i < trackLength; i++) {
                    var iHeartrate = trackLoader.heartRateAt(i);
                    //Problem is there are often HR points with value 0. This will be solved.
                    if (iHeartrate > 0)
                        iLastProperHeartRate = iHeartrate;
                    else
                        iHeartrate = iLastProperHeartRate;
                    //heartrate,elevation,distance,time,unixtime,speed,pace,pacevalue,paceimp,duration
                    JSTools.fncAddDataPoint(iHeartrate, trackLoader.elevationAt(i), trackLoader.distanceAt(i), trackLoader.timeAt(i), trackLoader.unixTimeAt(i), trackLoader.speedAt(i), trackLoader.paceStrAt(i), trackLoader.paceAt(i), trackLoader.paceImperialStrAt(i), trackLoader.durationAt(i));
                    JSTools.trackPointsAt.push(trackLoader.trackPointAt(i));
                }
                //Go through array with pause data points
                for (; i < pauseLength; i++) {
                    //add this track point to temporary array in JS.
                    JSTools.trackPausePointsTemporary.push(trackLoader.pausePositionAt(i));
                }
                //bHeartrateSupported = trackLoader.hasHeartRateData();
                //bPaceRelevantForWorkoutType = trackLoader.paceRelevantForWorkoutType();
                //iPausePositionsCount = trackLoader.pausePositionsCount();
                addActivityToMap();
                fillAltitudeProfile();
            }
        }

    }

    pageMenu: PageMenuPL {
        PageMenuItemPL {
            iconSource: styler.iconUploadToStrava !== undefined ? styler.iconUploadToStrava : ""
            text: qsTr("Send to Strava")
            visible: o2strava.linked
            onClicked: {
                var dialog = app.pages.push(Qt.resolvedUrl("StravaUploadPage.qml"));
                dialog.activityID = activitytitle.replace(/\s/g, '');
                dialog.tcx = tcx;
                dialog.activityName = activitytitle;
                dialog.activityDescription = trackLoader.description;
                dialog.activityType = kindstring;
            }
        }
        PageMenuItemPL {
            iconSource: styler.iconUploadToStrava !== undefined ? styler.iconUploadToStrava : ""
            text: qsTr("Send to FitTrackee")
            visible: o2fittrackee.linked
            onClicked: {
                var dialog = app.pages.push(Qt.resolvedUrl("FitTrackeeUploadPage.qml"));
                dialog.activityID = activitytitle.replace(/\s/g, '');
                dialog.tcx = tcx;
                dialog.activityName = activitytitle;
                dialog.activityDescription = trackLoader.description;
                dialog.activityType = kindstring;
            }
        }
        PageMenuItemPL {
            iconSource: styler.iconUploadToStrava !== undefined ? styler.iconUploadToStrava : ""
            text: qsTr("Send to FitPub")
            visible: app.fitpubLinked
            onClicked: {
                var dialog = app.pages.push(Qt.resolvedUrl("FitPubUploadPage.qml"));
                dialog.activityID = activitytitle.replace(/\s/g, '');
                dialog.tcx = rawGpx !== "" ? rawGpx : tcx;
                dialog.activityName = activitytitle;
                dialog.activityDescription = trackLoader.description;
                dialog.activityType = kindstring;
            }
        }

    }

}
