let gimbalState = {
    pitch: 0,
    roll: 0,
    yaw: 0
};

let tmpState = {
    time: 1,
    pitch: 0,
    roll: 0,
    yaw: 0
};

// sends move position data
function updateGimbal() {
    console.log(`Sending data -> time: ${tmpState.time} | Pitch: ${tmpState.pitch} | Roll: ${tmpState.roll} | Yaw: ${tmpState.yaw}`);

    // Check if the websocket is actually connected before sending
    if (websocket && websocket.readyState === WebSocket.OPEN) {
        // Convert the tmpState object into a JSON string
        const jsonString = JSON.stringify(tmpState);
        websocket.send(jsonString);
    } else {
        console.warn('WebSocket is not connected. Cannot send data.');
    }
}

// Test Button - sends 'test' action
const testBtn = document.getElementById('test-button');
testBtn.addEventListener('click', () => {
    websocket.send(JSON.stringify({ action: "test" }));
});

// Auto-Calibration Button - sends 'calibrate' action
const calibrateBtn = document.getElementById('calibrate-button');
calibrateBtn.addEventListener('click', () => {
    websocket.send(JSON.stringify({ action: "calibrate" }));
});

// Recenter Button - sends 'recenter' action
const recenterBtn = document.getElementById('recenter-button');
recenterBtn.addEventListener('click', () => {
    websocket.send(JSON.stringify({ action: "recenter" }));
});

const inputPitch = document.getElementById('pitch-input');
const inputRoll = document.getElementById('roll-input');
const inputYaw = document.getElementById('yaw-input');
const inputTime = document.getElementById('time-input');
const preciseBtn = document.getElementById('precise-button'); 

// Helper function to parse input and call send fuction
function applyPreciseSettings() {
    const tmpPitch = parseFloat(inputPitch.value);
    const tmpRoll = parseFloat(inputRoll.value);
    const tmpYaw = parseFloat(inputYaw.value);

    if (!isNaN(tmpPitch)) tmpState.pitch = tmpPitch;
    if (!isNaN(tmpRoll)) tmpState.roll = tmpRoll;
    if (!isNaN(tmpYaw)) tmpState.yaw = tmpYaw;
    
    const tmpTime = parseFloat(inputTime.value) || 1; 
    tmpState.time = gimbalState.time= tmpTime;

    inputPitch.value = "";
    inputRoll.value = "";
    inputYaw.value = ""; 

    updateGimbal();
}

// Precise Update Button
preciseBtn.addEventListener('click', applyPreciseSettings);

// if in input fields and enter is pressed then call parse inputs function
const preciseInputs = [inputPitch, inputRoll, inputYaw, inputTime];
preciseInputs.forEach(input => {
    input.addEventListener('keydown', (event) => {
        if (event.key === 'Enter') {
            applyPreciseSettings();
        }
    });
});

// -- WebSocket stuff
// Helper function to update status
function setStatus(state) {
    const statusTxt = document.getElementById('status-text');
    statusTxt.innerText = state;
}

// Dynamically get the ESP's IP address based on where the page is hosted
const gateway = `ws://${window.location.hostname}/ws`;
let websocket;

// Initialize the connection
function initWebSocket() {
    console.log('Trying to open a WebSocket connection...');
    websocket = new WebSocket(gateway);
    websocket.onopen = onOpen;
    websocket.onclose = onClose;
    websocket.onerror = onError;
    websocket.onmessage = onMessage;
}

function onOpen(event) {
    console.log('Connection opened');
    setStatus('Connected');
    updateUIPosition();
}

function onClose(event) {
    console.log('Connection closed');
    setStatus('Disconnected');
    // Try to reconnect every 2 seconds if the connection drops
    setTimeout(initWebSocket, 2000);
}

function onError(event) {
    console.error('WebSocket Error: ', event);
}

function onMessage(event) {
    const data = JSON.parse(event.data);
    handleReality(data);
}

// Start the connection when the page loads
window.addEventListener('load', initWebSocket);

// Update the display values (they only track real time values)
function handleReality(data) {
    gimbalState.pitch = data.pitch;
    gimbalState.roll = data.roll;
    gimbalState.yaw = data.yaw;
    updateUIPosition();
}

function updateUIPosition() {
    const pitchDisplay = document.getElementById('pitch-display');
    const rollDisplay = document.getElementById('roll-display');
    const yawDisplay = document.getElementById('yaw-display');

    pitchDisplay.innerHTML = gimbalState.pitch;
    rollDisplay.innerHTML = gimbalState.roll;
    yawDisplay.innerHTML = gimbalState.yaw;
}


