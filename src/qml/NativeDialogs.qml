import QtQuick
import QtQuick.Dialogs

// Seletores de arquivo e de pasta do Windows e do macOS (no Linux é o portal do desktop, em C++).
// Carregado por um Loader só quando `picker.useQmlDialogs`.
Item {
    id: root
    property var pendingFilters: ({})

    // "Imagens": "*.png *.jpg" -> "Imagens (*.png *.jpg)"
    function nameFilters(f) {
        const out = []
        for (const k in f) out.push(k + " (" + f[k] + ")")
        out.push(qsTr("Todos os arquivos") + " (*)")
        return out
    }

    FileDialog {
        id: fileDlg
        onAccepted: picker.deliver(selectedFiles.map(String))
        onRejected: picker.deliver([])
    }
    FolderDialog {
        id: folderDlg
        onAccepted: picker.deliver([String(selectedFolder)])
        onRejected: picker.deliver([])
    }
    Connections {
        target: picker
        function onDialogRequested(title, filters, multiple, folder) {
            if (folder) {
                folderDlg.title = title
                folderDlg.open()
            } else {
                fileDlg.title = title
                fileDlg.fileMode = multiple ? FileDialog.OpenFiles : FileDialog.OpenFile
                fileDlg.nameFilters = root.nameFilters(filters)
                fileDlg.open()
            }
        }
    }
}
