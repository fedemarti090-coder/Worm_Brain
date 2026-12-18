const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('electronAPI', {
    loadNeuralData: () => ipcRenderer.invoke('neural-data:load')
});

