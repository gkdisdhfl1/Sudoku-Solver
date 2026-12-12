pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SudokuSolver

Dialog {
    id: root

    required property SudokuBackend backend

    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? Math.round((parent.height - height) / 2) : 0

    width: 360
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    padding: 16

    readonly property bool isMrv: root.backend.algorithm === SudokuSolver.MRV

    background: Rectangle {
        color: "#ffffff"
        radius: 16
        border.color: "#e2e8f0"
        border.width: 1
    }

    ColumnLayout {
        width: parent.width
        spacing: 14

        // 1. 헤더
        Text {
            text: "Visualization Options"
            font.pixelSize: 18
            font.bold: true
            color: "#1e293b"
            Layout.alignment: Qt.AlignHCenter
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: "#f1f5f9"
        }

        // 2. 공통 옵션
        Text {
            text: "공통 시각화"
            font.pixelSize: 12
            font.bold: true
            color: "#64748b"
        }

        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    text: "3x3 후보 숫자 표시"
                    font.pixelSize: 13
                    font.bold: true
                    color: "#1e293b"
                }
                Text {
                    text: "빈 칸 내부에 가능한 1~9 후보를 표시합니다"
                    font.pixelSize: 11
                    color: "#64748b"
                }
            }
            Switch {
                checked: root.backend.showCandidates
                onToggled: root.backend.showCandidates = checked
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: "#f1f5f9"
        }

        // 3. MRV 전용 옵션
        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "MRV 전용 시각화"
                font.pixelSize: 12
                font.bold: true
                color: "#64748b"
            }
            Text {
                visible: !root.isMrv
                text: "(MRV 선택 시 적용)"
                font.pixelSize: 11
                color: "#94a3b8"
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 14
            enabled: root.isMrv
            opacity: root.isMrv ? 1.0 : 0.45

            // 3-1. 우선순위 히트맵
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                RowLayout {
                    Layout.fillWidth: true
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text {
                            text: "우선순위 히트맵 그라데이션"
                            font.pixelSize: 13
                            font.bold: true
                            color: "#1e293b"
                        }
                        Text {
                            text: "남은 후보가 적을수록 진한 민트색으로 표시합니다"
                            font.pixelSize: 11
                            color: "#64748b"
                        }
                    }
                    Switch {
                        checked: root.backend.showMrvHeatmap
                        onToggled: root.backend.showMrvHeatmap = checked
                    }
                }

                // 히트맵 4단계 색상 범례
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    opacity: root.backend.showMrvHeatmap ? 1.0 : 0.4

                    Text {
                        text: "우선순위 높음"
                        font.pixelSize: 10
                        color: "#64748b"
                    }
                    Repeater {
                        model: [
                            { label: "1", col: "#b8ebd0"},
                            { label: "2", col: "#d5f5e3"},
                            { label: "3", col: "#eafaf1"},
                            { label: "4", col: "#f4fcf7"},
                        ]
                        Rectangle {
                            id: swatch
                            required property var modelData
                            Layout.preferredHeight: 18
                            Layout.preferredWidth: 24
                            radius: 4
                            color: swatch.modelData.col
                            border.color: "#cbd5e1"
                            border.width: 1
                            Text {
                                anchors.centerIn: parent
                                text: swatch.modelData.label
                                font.pixelSize: 10
                                font.bold: true
                                color: "#1e293b"
                            }
                        }
                    }
                    Text {
                        text: "낮음"
                        font.pixelSize: 10
                        color: "#64748b"
                    }
                }
            }

            // 3-2. 최소 후보 갱신 스캔 표시
            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: "최소 후보 탐색(스캔) 표시"
                        font.pixelSize: 13
                        font.bold: true
                        color: "#1e293b"
                    }
                    Text {
                        text: "최소 후보 셀이 갱신될 때마다 보라색으로 강조합니다 (풀이 시작 시 적용)"
                        font.pixelSize: 11
                        color: "#64748b"
                    }
                }
                Switch {
                    checked: root.backend.showMrvScan
                    enabled: !root.backend.isBusy
                    onToggled: root.backend.showMrvScan = checked
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: "#f1f5f9"
        }

        // 4. 닫기 버튼
        Button {
            id: closeButton
            highlighted: true
            text: "Close"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 120
            Layout.preferredHeight: 36
            onClicked: root.close();
        }
    }
}
