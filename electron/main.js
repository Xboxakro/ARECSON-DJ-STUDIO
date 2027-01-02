const { app, BrowserWindow, session } = require('electron');
const path = require('path');
const MIDI_PERMISSIONS = new Set(['midi', 'midiSysex', 'midi-sysex']);
function configureMidiPermissions() {
  const ses = session.defaultSession;
  ses.setPermissionCheckHandler((_webContents, permission) => MIDI_PERMISSIONS.has(permission));
  ses.setPermissionRequestHandler((_webContents, permission, callback) => callback(MIDI_PERMISSIONS.has(permission)));
}
function createWindow() {
  const win = new BrowserWindow({
    width: 1440, height: 900, minWidth: 1050, minHeight: 620,
    backgroundColor: '#090d18', autoHideMenuBar: true,
    webPreferences: { contextIsolation: true, nodeIntegration: false, sandbox: true }
  });
  win.loadFile(path.join(__dirname, '..', 'index.html'));
}
app.whenReady().then(() => {
  configureMidiPermissions();
  createWindow();
  app.on('activate', () => { if (BrowserWindow.getAllWindows().length === 0) createWindow(); });
});
app.on('window-all-closed', () => { if (process.platform !== 'darwin') app.quit(); });
