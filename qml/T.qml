// a piece of text in one of the sizes of the app
import QtQuick 2.0

Text {
    property string kind: "body"                  // title, head, body, small, value
    color: kind === "small" ? app.dim : app.ink
    font.pixelSize: Math.round((kind === "title" ? 34 : kind === "head" ? 26 : kind === "small" ? 20 : kind === "value" ? 36 : 23) * app.k)
    font.bold: kind === "title" || kind === "head" || kind === "value"
    wrapMode: Text.Wrap
    textFormat: Text.PlainText                    // names, notes and texts from the vehicle are never markup
}
