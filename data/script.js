// --- 1. State Variables ---
// These variables hold the current position and speed of the gimbal.
let gimbalState = {
    speed: 0,
    pitch: 0,
    roll: 0,
    yaw: 0
};

// --- 2. DOM Elements ---
// Grabbing references to all the interactive elements in your HTML.
const speedInput = document.querySelector('#speed-section input');

const decPitchBtn = document.getElementById('dec-pitch');
const incPitchBtn = document.getElementById('inc-pitch');

const decRollBtn = document.getElementById('dec-roll');
const incRollBtn = document.getElementById('inc-roll');

const decYawBtn = document.getElementById('dec-yaw');
const incYawBtn = document.getElementById('inc-yaw');

const recenterBtn = document.getElementById('recenter-button');

// --- 3. Update Function ---
// This function handles what happens when a value changes. 
// Right now, it logs to the console, but this is where you would put your WebSocket or API call.
// function updateGimbal() {
//     console.log(`Sending data -> Speed: ${gimbalState.speed} | Pitch: ${gimbalState.pitch} | Roll: ${gimbalState.roll} | Yaw: ${gimbalState.yaw}`);
    
//     // Example: sendToHardwareAPI(gimbalState);
// }

// --- 4. Event Listeners ---

// Speed Input
speedInput.addEventListener('input', (event) => {
    // Parse the input value to a float, default to 0 if empty
    tmpSpeed = parseFloat(event.target.value);
    if (tmpSpeed <= 101 && tmpSpeed >= 0){
        gimbalState.speed = tmpSpeed;
    }
    updateGimbal();
});

// Pitch Controls
decPitchBtn.addEventListener('click', () => {
    gimbalState.pitch -= 1; // Decrease by 1 degree/unit
    updateGimbal();
});
incPitchBtn.addEventListener('click', () => {
    gimbalState.pitch += 1;
    updateGimbal();
});

// Roll Controls
decRollBtn.addEventListener('click', () => {
    gimbalState.roll -= 1;
    updateGimbal();
});
incRollBtn.addEventListener('click', () => {
    gimbalState.roll += 1;
    updateGimbal();
});

// Yaw Controls
decYawBtn.addEventListener('click', () => {
    gimbalState.yaw -= 1;
    updateGimbal();
});
incYawBtn.addEventListener('click', () => {
    gimbalState.yaw += 1;
    updateGimbal();
});

// Recenter Button
recenterBtn.addEventListener('click', () => {
    gimbalState.pitch = 0;
    gimbalState.roll = 0;
    gimbalState.yaw = 0;
    console.log("Recentering Gimbal...");
    updateGimbal();
});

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
}

function onOpen(event) {
    console.log('Connection opened');
    setStatus('Connected'); 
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

// Start the connection when the page loads
window.addEventListener('load', initWebSocket);

// --- 3. Update Function (Modified) ---
function updateGimbal() {
    console.log(`Sending data -> Speed: ${gimbalState.speed} | Pitch: ${gimbalState.pitch} | Roll: ${gimbalState.roll} | Yaw: ${gimbalState.yaw}`);
    
    // Check if the websocket is actually connected before sending
    if (websocket && websocket.readyState === WebSocket.OPEN) {
        // Convert the gimbalState object into a JSON string
        const jsonString = JSON.stringify(gimbalState);
        websocket.send(jsonString);
    } else {
        console.warn('WebSocket is not connected. Cannot send data.');
    }
}