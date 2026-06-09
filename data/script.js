// --- 1. State Variables ---
// These variables hold the current position and speed of the gimbal.
let gimbalState = {
    speed: 0,
    pitch: 0,
    roll: 0,
    yaw: 0
};

let tmpState = {
    speed: 0,
    pitch: 0,
    roll: 0,
    yaw: 0
};

// --- 2. DOM Elements ---
// Grabbing references to all the interactive elements in your HTML.
const speedInput = document.querySelector('#speed-input');
const speedBtn = document.getElementById('speed-button');

const decPitchBtn = document.getElementById('dec-pitch');
const incPitchBtn = document.getElementById('inc-pitch');

const decRollBtn = document.getElementById('dec-roll');
const incRollBtn = document.getElementById('inc-roll');

const decYawBtn = document.getElementById('dec-yaw');
const incYawBtn = document.getElementById('inc-yaw');

const calibrateBtn = document.getElementById('calibrate-button');
const recenterBtn = document.getElementById('recenter-button');

const preciseBtn = document.getElementById('precise-button');

// --- 3. Update Function ---
function updateGimbal() {
    console.log(`Sending data -> Speed: ${tmpState.speed} | Pitch: ${tmpState.pitch} | Roll: ${tmpState.roll} | Yaw: ${tmpState.yaw}`);
    
    // Check if the websocket is actually connected before sending
    if (websocket && websocket.readyState === WebSocket.OPEN) {
        // Convert the tmpState object into a JSON string
        const jsonString = JSON.stringify(tmpState);
        websocket.send(jsonString);
    } else {
        console.warn('WebSocket is not connected. Cannot send data.');
    }
}

// --- 4. Event Listeners ---

// Auto-Calibration Button
calibrateBtn.addEventListener('click', () => {
    websocket.send(JSON.stringify({action : "calibrate"}));
});

// Recenter Button
recenterBtn.addEventListener('click', () => {
    // gimbalState.pitch = 0;
    // gimbalState.roll = 0;
    // gimbalState.yaw = 0;

    // console.log("Recentering Gimbal...");
    // updateGimbal();
    websocket.send(JSON.stringify({action: "recenter"}));
});


// // Pitch Controls
// decPitchBtn.addEventListener('click', () => {
//     gimbalState.pitch -= 1; // Decrease by 1 degree/unit
//     updateGimbal();
// });
// incPitchBtn.addEventListener('click', () => {
//     gimbalState.pitch += 1;
//     updateGimbal();
// });

// // Roll Controls
// decRollBtn.addEventListener('click', () => {
//     gimbalState.roll -= 1;
//     updateGimbal();
// });
// incRollBtn.addEventListener('click', () => {
//     gimbalState.roll += 1;
//     updateGimbal();
// });

// // Yaw Controls
// decYawBtn.addEventListener('click', () => {
//     gimbalState.yaw -= 1;
//     updateGimbal();
// });
// incYawBtn.addEventListener('click', () => {
//     gimbalState.yaw += 1;
//     updateGimbal();
// });

// Speed Input
speedBtn.addEventListener('click', () => {
    // Parse the input value to a float, default to 0 if empty
    const tmpSpeed = parseFloat(speedInput.value);
    if (tmpSpeed <= 100 && tmpSpeed >= 0){
        gimbalState.speed = tmpSpeed;
        tmpState.speed = tmpSpeed;
        updateGimbal();
            // updateUI();
    }
});

// Precise Update Button
preciseBtn.addEventListener('click', () => {
    tmpState.pitch = parseFloat(document.getElementById('pitch-input').value) || 0.0;
    tmpState.roll = parseFloat(document.getElementById('roll-input').value) || 0.0;
    tmpState.yaw = parseFloat(document.getElementById('yaw-input').value) || 0.0;
    updateGimbal();
})

function setStatus(state){
    const statusTxt = document.getElementById('status-text');
    statusTxt.innerText = state;
}

// --- WebSocket Setup ---
// Dynamically get the ESP's IP address based on where the page is hosted
const gateway = `ws://${window.location.hostname}/ws`;
let websocket;

// Initialize the connection
function initWebSocket() {
    console.log('Trying to open a WebSocket connection...');
    websocket = new WebSocket(gateway);
    websocket.onopen    = onOpen;
    websocket.onclose   = onClose;
    websocket.onerror   = onError;
    websocket.onmessage = onMessage;
}

function onOpen(event) {
    console.log('Connection opened');
    setStatus('Connected'); 
    updateUI();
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

// Update the display values (only they track real time values)
function handleReality(data){
    gimbalState.pitch = data.pitch;
    gimbalState.roll = data.roll;
    gimbalState.yaw = data.yaw;
    updateUI();
}

function updateUI(){
    const pitchDisplay = document.getElementById('pitch-display');
    const rollDisplay = document.getElementById('roll-display');
    const yawDisplay = document.getElementById('yaw-display');
    const speedDisplay = document.getElementById('speed-display');

    pitchDisplay.innerHTML = gimbalState.pitch;
    rollDisplay.innerHTML = gimbalState.roll;
    yawDisplay.innerHTML = gimbalState.yaw;
    speedDisplay.innerHTML = gimbalState.speed;
}
