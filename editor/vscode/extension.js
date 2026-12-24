const vscode = require("vscode");
const fs = require("fs");
const path = require("path");
const { execFile } = require("child_process");

/* Çalışma klasöründeki ikililer bilerek aranmaz: açılan bir proje
   kendi programını kendiliğinden çalıştırtamamalı. */
function ayazYolu(context) {
  const ayar = vscode.workspace.getConfiguration("ayaz").get("yol");
  if (ayar) return ayar;
  const gomulu = path.join(context.extensionPath, "bin", process.platform === "win32" ? "ayaz.exe" : "ayaz");
  return fs.existsSync(gomulu) ? gomulu : "ayaz";
}

function activate(context) {
  const tanilar = vscode.languages.createDiagnosticCollection("ayaz");

  function denetle(belge) {
    if (!vscode.workspace.isTrusted || belge.languageId !== "ayaz" || belge.uri.scheme !== "file") return;
    execFile(ayazYolu(context), ["denetle", belge.fileName], { encoding: "utf8", timeout: 10000 }, (_hata, _cikti, stderr) => {
      const liste = [];
      for (const satir of String(stderr).split(/\r?\n/)) {
        const e = satir.match(/^\[.*, satır (\d+)\] sözdizimi hatası: (.*)$/);
        if (!e) continue;
        const no = Math.min(Math.max(Number(e[1]) - 1, 0), belge.lineCount - 1);
        liste.push(new vscode.Diagnostic(belge.lineAt(no).range, e[2], vscode.DiagnosticSeverity.Error));
      }
      tanilar.set(belge.uri, liste);
    });
  }

  async function calistir() {
    const editor = vscode.window.activeTextEditor;
    if (!editor || editor.document.languageId !== "ayaz") return;
    if (!vscode.workspace.isTrusted) {
      vscode.window.showWarningMessage("Ayaz programı çalıştırmak için klasöre güvenmeniz gerekir.");
      return;
    }
    if (editor.document.isUntitled) {
      vscode.window.showWarningMessage("Önce dosyayı .ayaz uzantısıyla kaydedin.");
      return;
    }
    await editor.document.save();
    const dosya = editor.document.fileName;
    const is = new vscode.Task(
      { type: "process" }, vscode.TaskScope.Workspace, path.basename(dosya), "ayaz",
      new vscode.ProcessExecution(ayazYolu(context), [dosya], { cwd: path.dirname(dosya) }), []);
    is.presentationOptions = { clear: true, focus: true };
    await vscode.tasks.executeTask(is);
  }

  context.subscriptions.push(
    tanilar,
    vscode.commands.registerCommand("ayaz.calistir", calistir),
    vscode.workspace.onDidOpenTextDocument(denetle),
    vscode.workspace.onDidSaveTextDocument(denetle),
    vscode.workspace.onDidCloseTextDocument((b) => tanilar.delete(b.uri)),
  );
  vscode.workspace.textDocuments.forEach(denetle);
}

module.exports = { activate, deactivate() {} };
