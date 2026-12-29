import QtQuick 2.15
import QtQuick.Window 2.15
import SAHW 1.0

Window {
    id: root
    visible: true
    visibility: startWindowed ? Window.Windowed : Window.FullScreen
    width: startWindowed ? initialWidth : 1600
    height: startWindowed ? initialHeight : 900
    minimumWidth: 960
    minimumHeight: 540
    title: "SAHW — stay-at-home wife"
    color: "#78b8e2"

    property bool petsMode: game.petsPlayer
    property color ink: "#3a2818"
    property color cream: "#fff3d8"
    property color gold: "#f2c15a"
    property color muted: "#d6c5a6"
    property color cardBg: "#d92b2118"
    property color cardBorder: "#99f2cf8f"

    function isGameKey(key) {
        return key === Qt.Key_Left || key === Qt.Key_Right
            || key === Qt.Key_Up || key === Qt.Key_Down
            || key === Qt.Key_A || key === Qt.Key_D || key === Qt.Key_W || key === Qt.Key_S
            || key === Qt.Key_Space || key === Qt.Key_Tab;
    }

    function refocus() {
        if (root.active)
            keyCatcher.forceActiveFocus();
    }

    onActiveChanged: refocus()

    // --- 3D scene -----------------------------------------------------------
    Scene3DItem {
        id: sceneItem
        anchors.fill: parent
        engine: game
    }

    // --- Top-left: score and counters --------------------------------------
    Rectangle {
        id: leftPanel
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.leftMargin: 22
        anchors.topMargin: 22
        width: 304
        height: 156
        radius: 18
        color: root.cardBg
        border.color: root.cardBorder
        border.width: 1.3

        Column {
            anchors.fill: parent
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            anchors.topMargin: 15
            anchors.bottomMargin: 15
            spacing: 6

            Row {
                spacing: 10
                Text {
                    text: "SAHW"
                    color: root.cream
                    font.family: "DejaVu Sans"
                    font.pixelSize: 27
                    font.bold: true
                    font.letterSpacing: 1.5
                }
                Text {
                    anchors.baseline: parent.children[0].baseline
                    text: "stay-at-home wife"
                    color: root.gold
                    font.family: "DejaVu Sans"
                    font.pixelSize: 11
                    font.letterSpacing: 0.7
                }
            }

            Rectangle {
                width: parent.width
                height: 1
                color: "#55f2cf8f"
            }

            Row {
                width: parent.width
                spacing: 16

                Column {
                    spacing: 0
                    Text {
                        text: game.score
                        color: root.gold
                        font.family: "DejaVu Sans"
                        font.pixelSize: 38
                        font.bold: true
                    }
                    Text {
                        text: "ОЧКИ"
                        color: root.muted
                        font.family: "DejaVu Sans"
                        font.pixelSize: 10
                        font.bold: true
                        font.letterSpacing: 1.5
                    }
                }

                Rectangle {
                    width: 1
                    height: 58
                    anchors.verticalCenter: parent.verticalCenter
                    color: "#44f2cf8f"
                }

                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 6
                    Row {
                        spacing: 8
                        Rectangle {
                            width: 9; height: 9; radius: 4.5
                            anchors.verticalCenter: parent.verticalCenter
                            color: "#8fd07a"
                        }
                        Text {
                            text: "Покормлено: " + game.fedCount
                            color: root.cream
                            font.family: "DejaVu Sans"
                            font.pixelSize: 14
                        }
                    }
                    Row {
                        spacing: 8
                        Rectangle {
                            width: 9; height: 9; radius: 4.5
                            anchors.verticalCenter: parent.verticalCenter
                            color: "#e8a55a"
                        }
                        Text {
                            text: "Убрано в компост: " + game.cleanedCount
                            color: root.cream
                            font.family: "DejaVu Sans"
                            font.pixelSize: 14
                        }
                    }
                }
            }
        }
    }

    // Carried item chip under the left panel.
    Rectangle {
        id: carryPanel
        anchors.left: leftPanel.left
        anchors.top: leftPanel.bottom
        anchors.topMargin: 10
        width: leftPanel.width
        height: carryLabel.implicitHeight + 24
        radius: 14
        color: "#f4e4b8"
        border.color: "#e2a83c"
        border.width: 1.2
        visible: game.carryText.length > 0

        Rectangle {
            width: 7
            height: parent.height - 16
            radius: 3.5
            anchors.left: parent.left
            anchors.leftMargin: 9
            anchors.verticalCenter: parent.verticalCenter
            color: "#c47a2c"
        }
        Text {
            id: carryLabel
            anchors.left: parent.left
            anchors.leftMargin: 26
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            text: game.carryText
            color: root.ink
            font.family: "DejaVu Sans"
            font.pixelSize: 14
            font.bold: true
            wrapMode: Text.WordWrap
        }
    }

    // --- Top-right: role, key and hint summary -----------------------------
    Rectangle {
        id: rightPanel
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.rightMargin: 22
        anchors.topMargin: 22
        width: 382
        height: 162
        radius: 18
        color: root.cardBg
        border.color: root.cardBorder
        border.width: 1.3

        Column {
            anchors.fill: parent
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            anchors.topMargin: 15
            anchors.bottomMargin: 14
            spacing: 5

            Text {
                text: "ВАША РОЛЬ"
                color: root.muted
                font.family: "DejaVu Sans"
                font.pixelSize: 10
                font.bold: true
                font.letterSpacing: 1.6
            }
            Text {
                width: parent.width
                text: game.petsPlayer
                      ? (game.activePetName + " — ваш питомец")
                      : "Домохозяйка — ваш персонаж"
                color: root.cream
                font.family: "DejaVu Sans"
                font.pixelSize: 19
                font.bold: true
                elide: Text.ElideRight
            }
            Text {
                width: parent.width
                text: game.petsPlayer
                      ? "Tab — сменить питомца; второй ждёт."
                      : "Собака и Кошка гуляют и шалят сами по себе."
                color: root.muted
                font.family: "DejaVu Sans"
                font.pixelSize: 12
                elide: Text.ElideRight
            }

            Rectangle {
                width: parent.width
                height: 1
                color: "#55f2cf8f"
            }

            Row {
                width: parent.width
                spacing: 9
                Rectangle {
                    width: 10; height: 10; radius: 5
                    anchors.top: parent.top
                    anchors.topMargin: 4
                    color: game.keyFound ? root.gold : "#9b8a70"
                }
                Text {
                    width: parent.width - 20
                    text: game.keyFound
                          ? "Ключ ролей найден! Коснитесь его снова, чтобы вернуть роли."
                          : "Ключ ролей спрятан среди вещей у дома."
                    color: game.keyFound ? root.gold : root.muted
                    font.family: "DejaVu Sans"
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                    lineHeight: 1.05
                }
            }
            Text {
                text: game.keyFound
                      ? ("Переключений ролей: " + game.keySwaps)
                      : "Ищите необычное сияние у предметов."
                color: game.keyFound ? root.cream : "#b9a98d"
                font.family: "DejaVu Sans"
                font.pixelSize: 11
            }
        }
    }

    // Warning chip under the right panel when an AI pet demands food.
    Rectangle {
        id: demandPanel
        anchors.right: rightPanel.right
        anchors.top: rightPanel.bottom
        anchors.topMargin: 10
        width: Math.min(rightPanel.width, demandLabel.implicitWidth + 44)
        height: 42
        radius: 21
        color: "#e69a2f22"
        border.color: "#ffd18a"
        border.width: 1.2
        visible: game.petStatusText.length > 0

        Text {
            id: demandLabel
            anchors.centerIn: parent
            text: "!  " + game.petStatusText
            color: "#ffe9b4"
            font.family: "DejaVu Sans"
            font.pixelSize: 14
            font.bold: true
        }
    }

    // --- Toast above the bottom hint bar ------------------------------------
    Rectangle {
        id: toastPanel
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: hintBar.top
        anchors.bottomMargin: 14
        width: Math.min(root.width - 48, Math.max(300, game.toastText.length * 10.2 + 56))
        height: toastLabel.implicitHeight + 26
        radius: 19
        color: "#e62b2118"
        border.color: "#99f2cf8f"
        border.width: 1.2
        visible: game.toastText.length > 0

        Text {
            id: toastLabel
            anchors.centerIn: parent
            width: parent.width - 44
            text: game.toastText
            color: "#fff2d6"
            font.family: "DejaVu Sans"
            font.pixelSize: 15
            font.bold: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }
    }

    // --- Bottom hint bar -----------------------------------------------------
    Rectangle {
        id: hintBar
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20
        width: Math.min(root.width - 44, 940)
        height: hintColumn.implicitHeight + 22
        radius: 17
        color: "#cc2b2118"
        border.color: "#77f2cf8f"
        border.width: 1.1

        Column {
            id: hintColumn
            anchors.centerIn: parent
            width: parent.width - 40
            spacing: 3

            Text {
                width: parent.width
                text: game.hintText
                color: root.cream
                font.family: "DejaVu Sans"
                font.pixelSize: 15
                font.bold: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
            Text {
                width: parent.width
                text: "F11 — полный экран   •   Ctrl+R — новая игра   •   Esc — выход"
                color: root.muted
                font.family: "DejaVu Sans"
                font.pixelSize: 12
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
        }
    }

    // --- Keyboard focus and input forwarding --------------------------------
    Item {
        id: keyCatcher
        anchors.fill: parent
        focus: true

        Keys.onPressed: function(event) {
            if (event.key === Qt.Key_F11) {
                root.visibility = (root.visibility === Window.FullScreen)
                        ? Window.Windowed : Window.FullScreen;
                event.accepted = true;
                return;
            }
            if (event.key === Qt.Key_Escape) {
                Qt.quit();
                event.accepted = true;
                return;
            }
            if (event.key === Qt.Key_R && (event.modifiers & Qt.ControlModifier) !== 0) {
                game.newGame();
                event.accepted = true;
                return;
            }
            if (root.isGameKey(event.key)) {
                game.keyPress(event.key, event.isAutoRepeat);
                event.accepted = true;
            }
        }

        Keys.onReleased: function(event) {
            if (root.isGameKey(event.key)) {
                game.keyRelease(event.key, event.isAutoRepeat);
                event.accepted = true;
            } else if (event.key === Qt.Key_F11 || event.key === Qt.Key_Escape
                       || event.key === Qt.Key_R) {
                event.accepted = true;
            }
        }
    }

    Component.onCompleted: keyCatcher.forceActiveFocus()
}
