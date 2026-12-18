const { app, BrowserWindow, ipcMain } = require('electron');
const { readFile } = require('fs/promises');
const path = require('path');

let win;

ipcMain.handle('neural-data:load', async () => {
    const dataPath = path.resolve(__dirname, '..', 'data');
    const [neuronPositions, synapses] = await Promise.all([
        readFile(path.join(dataPath, 'neuron-positions.csv'), 'utf8'),
        readFile(path.join(dataPath, 'sinapsi-list.csv'), 'utf8')
    ]);
    return { neuronPositions, synapses };
});

function createWindow() {
    win = new BrowserWindow({
        width: 1200,
        height: 800,
        icon: path.join(__dirname, 'public', 'logo.png'),
        autoHideMenuBar : true,
        webPreferences: {
            preload: path.join(__dirname, 'preload.js'),
            nodeIntegration: false,
            contextIsolation: true
        }
    });

    win.loadFile('public/index.html');
}

app.whenReady().then(() => {
    createWindow();

    app.on('activate', () => {
        if (BrowserWindow.getAllWindows().length === 0) createWindow();
    });
});

app.on('window-all-closed', () => {
    if (process.platform !== 'darwin') app.quit();
});
