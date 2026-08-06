%% Initialize Serial Port
portName = "/dev/ttyACM1"; 
baudRate = 1000000;
s = serialport(portName, baudRate);
s.Timeout = 0.05; % 50ms fail-medium
flush(s);

%% 1. Start from a known center
disp('Recentering Gimbal...');
packet = buildGimbalCmd(2, 0, 0, 0, 0); 
write(s, packet, "uint8");
read(s, 20, "uint8"); % Catch the initial 20-byte telemetry
pause(2.0); % Give it plenty of time to settle at 0,0,0

%% 2. Data Gathering Setup
duration = 3.0; % Seconds
target_rate = 200; % 200Hz polling = 5ms
period = 1 / target_rate;
num_commands = ceil(duration * target_rate);

timestamps  = zeros(num_commands, 1);
att_yaw_log = NaN(num_commands, 1);
gz_log      = NaN(num_commands, 1); % IMU Z-axis Gyro
cmd_yaw_log = zeros(num_commands, 1);

disp('Starting True Step Response Test with IMU Fusion...');
tic; toc; % Warm up timer
t_start = tic;

%% 3. The Main Deterministic Loop
for k = 1:num_commands
    current_time = toc(t_start);
    
    % --- THE STEP LOGIC ---
    if current_time >= 1.0 && current_time < 2.5
        current_yaw_speed = 3600; % 360.0 deg/s
    else
        current_yaw_speed = 0;
    end
    
    cmd_yaw_log(k) = current_yaw_speed / 10.0; % Log for plotting
    
   % --- I/O AND MEASUREMENT ---
    packet = buildGimbalCmd(4, 0, 0, current_yaw_speed, 0);
    write(s, packet, "uint8");
    
    if s.NumBytesAvailable >= 20
        data = read(s, 20, "uint8");
        if data(1) == 254
            % Extract IMU Gyro Z (Bytes 12 & 13)
            gz_log(k) = double(typecast(uint8(data(12:13)), 'int16')) / 10.0;
            
            % Extract DJI Attitude Yaw (Bytes 18 & 19)
            att_yaw_log(k) = double(typecast(uint8(data(18:19)), 'int16')) / 10.0;
        end
    else
        att_yaw_log(k) = NaN;
        gz_log(k) = NaN;
    end
    timestamps(k) = current_time;
    
    % --- TIMING ENFORCEMENT ---
    target_time = k * period;
    while toc(t_start) < target_time
        % Busy-wait
    end
end

%% 4. Emergency Stop
disp('Test complete. Freezing motors...');
packet = buildGimbalCmd(4, 0, 0, 0, 0); 
write(s, packet, "uint8");
pause(0.1);
clear s;
disp("Port closed.");

%% 5. Data Processing 
valid_idx = ~isnan(att_yaw_log) & ~isnan(gz_log);
t_clean = timestamps(valid_idx);
yaw_gimbal = att_yaw_log(valid_idx);
yaw_rate_imu = gz_log(valid_idx);
cmd_clean = cmd_yaw_log(valid_idx);

% Unwrap gimbal yaw
yaw_gimbal = unwrap(yaw_gimbal * (pi/180)) * (180/pi);

% Derive velocity from the chunky Gimbal data (for baseline comparison)
dt = [0; diff(t_clean)];
yaw_rate_gimbal = [0; diff(yaw_gimbal) ./ dt(2:end)];

% Integrate IMU velocity to get smooth position
% We add yaw_gimbal(1) to align the IMU's starting position with the gimbal's
yaw_pos_imu = yaw_gimbal(1) + cumtrapz(t_clean, yaw_rate_imu);

%% 6. Visual Analysis
figure('Position', [100, 100, 1000, 800]);

% Plot 1: Position over Time
subplot(2,1,1);
plot(t_clean, yaw_gimbal, 'Color', [0.7 0.7 0.7], 'LineWidth', 2, 'DisplayName', 'DJI Telemetry (Staircase)');
hold on;
plot(t_clean, yaw_pos_imu, 'b-', 'LineWidth', 2, 'DisplayName', 'IMU Integrated Position');
xline(1.0, 'r--', 'Command Sent', 'LabelVerticalAlignment', 'bottom', 'HandleVisibility', 'off');
title('RS 2 Yaw Axis: Mechanical Position Response');
ylabel('Angle (deg)');
legend('Location', 'northwest');
grid on;

% Plot 2: Velocity Step Response
subplot(2,1,2);
% plot(t_clean, yaw_rate_gimbal, 'Color', [0.7 0.7 0.7], 'LineWidth', 1, 'DisplayName', 'DJI Derived Velocity (Spikes)');
hold on;
plot(t_clean, yaw_rate_imu, 'b-', 'LineWidth', 1.5, 'DisplayName', 'IMU True Velocity');
plot(t_clean, cmd_clean, 'r-', 'LineWidth', 1.5, 'DisplayName', 'Commanded Step');
xline(1.0, 'r--', 'LabelVerticalAlignment', 'bottom', 'HandleVisibility', 'off');
title('RS 2 Yaw Axis: True Velocity Response');
xlabel('Time (s)');
ylabel('Velocity (deg/s)');
legend('Location', 'northwest');
ylim([-400 450]); % Keeps the spikes from destroying the Y-axis scale
grid on;

%% --- HELPER FUNCTION ---
function packet = buildGimbalCmd(cmd_id, pitch, roll, yaw, time_val)
    p_bytes = typecast(int16(pitch), 'uint8');
    r_bytes = typecast(int16(roll), 'uint8');
    y_bytes = typecast(int16(yaw), 'uint8');
    t_bytes = typecast(uint8(time_val), 'uint8');
    
    payload = [uint8(cmd_id), p_bytes, r_bytes, y_bytes, t_bytes];
    checksum_val = mod(sum(double(payload)), 256);
    packet = [uint8(255), payload, uint8(checksum_val)];
end