let gimbalState = {
    pitch: 0,
    roll: 0,
    yaw: 0
};

let gimbalAttitude = {
    pitch: 0,
    roll: 0,
    yaw: 0
}

let tmpState = {
    time: 0.1,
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
    resetSpeedSliders();
    websocket.send(JSON.stringify({ action: "test" }));
});

// Auto-Calibration Button - sends 'calibrate' action
const calibrateBtn = document.getElementById('calibrate-button');
calibrateBtn.addEventListener('click', () => {
    resetSpeedSliders();
    websocket.send(JSON.stringify({ action: "calibrate" }));
});

// Recenter Button - sends 'recenter' action
const recenterBtn = document.getElementById('recenter-button');
recenterBtn.addEventListener('click', () => {
    resetSpeedSliders();
    websocket.send(JSON.stringify({ action: "recenter" }));
});

const inputPitch = document.getElementById('pitch-input');
const inputRoll = document.getElementById('roll-input');
const inputYaw = document.getElementById('yaw-input');
const inputTime = document.getElementById('time-input');
const preciseBtn = document.getElementById('precise-button'); 

// Helper function to parse input and call send function
function applyPreciseSettings() {
const tmpPitch = parseFloat(inputPitch.value);
    const tmpRoll = parseFloat(inputRoll.value);
    const tmpYaw = parseFloat(inputYaw.value);
    const tmpTime = parseFloat(inputTime.value) || 0;

    // Scale by 10 and round to nearest integer to avoid floating point errors
    if (!isNaN(tmpPitch)) tmpState.pitch = Math.round(tmpPitch * 10);
    if (!isNaN(tmpRoll)) tmpState.roll = Math.round(tmpRoll * 10);
    if (!isNaN(tmpYaw)) tmpState.yaw = Math.round(tmpYaw * 10);
    
    tmpState.time = Math.round(tmpTime * 10);

    resetSpeedSliders();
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
let speedInterval;

function onOpen(event) {
    console.log('Connection opened');
    setStatus('Connected');

    resetSpeedSliders();
    updateJointUI(0,0,0);
    updateAttitudeUI(0,0,0);

    speedInterval = setInterval(updateSpeedGimbal, 400);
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
    let data;
    try {
        data = JSON.parse(event.data);
    } catch (e) {
        console.error("Garbage JSON received:", event.data);
        return;
    }

    // 1. Check for Joint Data
    if (data.pitch !== undefined) {
        // console.log(`Joints -> P: ${data.pitch}  R: ${data.roll}  Y: ${data.yaw}`);
        updateJointUI(data.pitch/10, data.roll/10, data.yaw/10);
    }

    // 2. Check for Attitude Data
    if (data.att_pitch !== undefined) {
        // console.log(`Attitude -> A_P: ${data.att_pitch}  A_R: ${data.att_roll}  A_Y: ${data.att_yaw}`);
        updateAttitudeUI(data.att_pitch, data.att_roll/10, data.att_yaw/10);
    }
};

function updateJointUI(pitch, roll, yaw) {
    document.getElementById('pitch-display').innerText = pitch.toFixed(1);
    document.getElementById('roll-display').innerText  = roll.toFixed(1);
    document.getElementById('yaw-display').innerText   = yaw.toFixed(1);
}

function updateAttitudeUI(att_pitch, att_roll, att_yaw) {
    document.getElementById('pitch-attitude').innerText = att_pitch.toFixed(1);
    document.getElementById('roll-attitude').innerText  = att_roll.toFixed(1);
    document.getElementById('yaw-attitude').innerText   = att_yaw.toFixed(1);
}
// Start the connection when the page loads
window.addEventListener('load', initWebSocket);

var pitchSlider = document.getElementById("pitch-speed");
var rollSlider = document.getElementById("roll-speed");
var yawSlider = document.getElementById("yaw-speed");
var pitchOutput = document.getElementById("pitch-output");
var rollOutput = document.getElementById("roll-output");
var yawOutput = document.getElementById("yaw-output");

pitchOutput.innerHTML = pitchSlider.value; // Display the default slider value
rollOutput.innerHTML = rollSlider.value; // Display the default slider value
yawOutput.innerHTML = yawSlider.value; // Display the default slider value

// Update the current slider value (each time you drag the slider handle)
pitchSlider.oninput = function() { 
    pitchOutput.innerHTML = this.value;
    updateSpeedGimbal();
}

rollSlider.oninput = function() {
    rollOutput.innerHTML = this.value;
    updateSpeedGimbal();
}

yawSlider.oninput = function() {
    yawOutput.innerHTML = this.value;
    updateSpeedGimbal();
}


function resetSpeedSliders(){
    pitchSlider.value = 0;
    pitchOutput.innerHTML = 0;
    rollSlider.value = 0;
    rollOutput.innerHTML = 0;
    yawSlider.value = 0;
    yawOutput.innerHTML = 0;
}

const resetBtn = document.getElementById('stop-button');
resetBtn.addEventListener('click', () => {
    resetSpeedSliders();
    // updateSpeedGimbal();
});

function updateSpeedGimbal(){

    let speedState = {
        pitch: Math.round(parseFloat(pitchSlider.value) * 10),
        roll: Math.round(parseFloat(rollSlider.value) * 10),
        yaw: Math.round(parseFloat(yawSlider.value) * 10)
    };

    if (speedState.pitch == 0 && speedState.roll == 0 && speedState.yaw == 0){
        return;
    }

    console.log(`Sending speed data -> Pitch: ${speedState.pitch} | Roll: ${speedState.roll} | Yaw: ${speedState.yaw}`);

    if (websocket && websocket.readyState === WebSocket.OPEN) {
        websocket.send(JSON.stringify(speedState));
    } else {
        console.warn('WebSocket is not connected. Cannot send speed data.');
    }
}
