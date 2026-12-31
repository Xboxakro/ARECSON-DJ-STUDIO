const { app, BrowserWindow, session } = require('electron');
const path = require('path');
function createWindow() {
  const win = new BrowserWindow({
    width: 1440, height: 900, minWidth: 1050, minHeight: 700,
    backgroundColor: '#090d18', autoHideMenuBar: true,
    webPreferences: { contextIsolation: true, nodeIntegration: false, sandbox: true }
  });
  win.loadFile(path.join(__dirname, '..', 'index.html'));
}
app.whenReady().then(() => {
  session.defaultSession.setPermissionCheckHandler((_wc, permission) =>
    permission === 'midi' || permission === 'midi-sysex');
  session.defaultSession.setPermissionRequestHandler((_wc, permission, callback) =>
    callback(permission === 'midi' || permission === 'midi-sysex'));
  createWindow();
  app.on('activate', () => { if (BrowserWindow.getAllWindows().length === 0) createWindow(); });
});
app.on('window-all-closed', () => { if (process.platform !== 'darwin') app.quit(); });