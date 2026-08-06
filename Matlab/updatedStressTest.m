%% Initialize Serial Port
portName = "/dev/ttyACM1"; 
baudRate = 1000000;
clear s;
s = serialport(portName, baudRate);
s.Timeout = 0.015; % 15ms fail-fast
flush(s);

%% 1. Start from a known center
disp('Recentering Gimbal...');
packet = buildGimbalCmd(2, 0, 0, 0, 0); % Cmd 2: Recenter
write(s, packet, "uint8");
read(s, 20, "uint8"); % Catch the initial echo/telemetry (Updated to 20 bytes)
pause(1.5); 

%% 2. Data Gathering Setup
duration = 20.0; % Seconds
target_rate = 200; % 200Hz polling = 5ms
period = 1 / target_rate;
num_commands = ceil(duration * target_rate);

% Preallocate arrays for massive performance gain
timestamps  = zeros(num_commands, 1);
rtt_latency = zeros(num_commands, 1);

% Preallocate telemetry arrays with NaN 
att_pitch_log   = NaN(num_commands, 1);
att_roll_log    = NaN(num_commands, 1);
att_yaw_log     = NaN(num_commands, 1);

% Preallocate IMU arrays
ax_log = NaN(num_commands, 1);
ay_log = NaN(num_commands, 1);
az_log = NaN(num_commands, 1);
gx_log = NaN(num_commands, 1);
gy_log = NaN(num_commands, 1);
gz_log = NaN(num_commands, 1);

% Command logs (to compare against actual movement)
cmd_yaw_log = zeros(num_commands, 1);

%% 3. The Glitch State Machine Variables
current_pitch = 0;
current_roll = 0;
current_yaw = 0;
next_glitch_time = 0;
is_stuttering = false;

disp('Starting Erratic Stress Test with Telemetry...');
tic; toc; % Warm up timer
t_start = tic;

%% 4. The Main Deterministic Loop
for k = 1:num_commands
    current_time = toc(t_start);
    
    % --- STATE MACHINE ---
    if current_time >= next_glitch_time
        if is_stuttering
            % End stutter, pick a new violent direction
            dir_yaw   = sign(rand() - 0.5); 
            dir_pitch = sign(rand() - 0.5);
            dir_roll  = sign(rand() - 0.5);
            
            speed_mag = 2800 + randi([0, 800]);
            
            current_yaw   = dir_yaw   * speed_mag;
            current_pitch = dir_pitch * speed_mag;
            current_roll  = dir_roll  * speed_mag;
            
            is_stuttering = false;
            next_glitch_time = current_time + (0.02 + rand() * 0.1); 
        else
            % End movement, 40% chance to stutter/freeze
            if rand() > 0.6
                current_yaw = 0; current_pitch = 0; current_roll = 0;
                is_stuttering = true;
                next_glitch_time = current_time + (0.03 + rand() * 0.07); 
            else
                next_glitch_time = current_time; 
            end
        end
    end
    
    cmd_yaw_log(k) = current_yaw / 10.0; % Store what we asked it to do
    
    % --- I/O AND MEASUREMENT ---
    packet = buildGimbalCmd(4, current_pitch, current_roll, current_yaw, 0);
    rtt_timer = tic;
    
    write(s, packet, "uint8");
    % Expecting 20 bytes: Start(1) + IMU(12) + Att(6) + Checksum(1)
    if s.NumBytesAvailable >= 20
        echo_data = read(s, 20, "uint8"); 
        rtt_latency(k) = toc(rtt_timer);
        
        % --- VALIDATION & PARSING ---
        if echo_data(1) == 254 % 0xFE (Start Byte matches)
            % 1. Parse IMU Data (Bytes 2 to 13)
            ax_log(k) = double(typecast(uint8(echo_data(2:3)), 'int16'));
            ay_log(k) = double(typecast(uint8(echo_data(4:5)), 'int16'));
            az_log(k) = double(typecast(uint8(echo_data(6:7)), 'int16'));
            gx_log(k) = double(typecast(uint8(echo_data(8:9)), 'int16'));
            gy_log(k) = double(typecast(uint8(echo_data(10:11)), 'int16'));
            gz_log(k) = double(typecast(uint8(echo_data(12:13)), 'int16'));
            
            % 2. Parse Attitude Data (Bytes 14 to 19)
            att_pitch_log(k) = double(typecast(uint8(echo_data(14:15)), 'int16')) / 10.0;
            att_roll_log(k)  = double(typecast(uint8(echo_data(16:17)), 'int16')) / 10.0;
            att_yaw_log(k)   = double(typecast(uint8(echo_data(18:19)), 'int16')) / 10.0;
        else
            rtt_latency(k) = NaN; % Corrupt frame
        end
    else
        rtt_latency(k) = NaN; % Timeout or partial read
    end
    
    timestamps(k) = current_time;
    
    % --- TIMING ENFORCEMENT ---
    target_time = k * period;
    while toc(t_start) < target_time
        % Busy-wait
    end
end

%% 5. The Sudden Death & Reset
disp('Sequence complete. Freezing and Recentering...');
packet = buildGimbalCmd(4, 0, 0, 0, 0); 
write(s, packet, "uint8");
pause(0.1);
packet = buildGimbalCmd(2, 0, 0, 0, 0); 
write(s, packet, "uint8");
pause(1.5);
clear s;
disp("Test complete. Port closed.");

%% 6. Data Analysis
rtt_ms = rtt_latency * 1000; 
valid_rtt = rtt_ms(~isnan(rtt_ms));
dropped = num_commands - length(valid_rtt);

fprintf('\n--- TEST RESULTS ---\n');
fprintf('Commands Sent: %d\n', num_commands);
fprintf('Target Rate:   %d Hz\n', target_rate);
if ~isempty(valid_rtt)
    fprintf('Mean RTT:      %.3f ms\n', mean(valid_rtt));
    fprintf('Max RTT:       %.3f ms (Worst case)\n', max(valid_rtt));
end
fprintf('Dropped:       %d (%.2f%%)\n', dropped, (dropped/num_commands)*100);
disp('--------------------');

%% 7. Visuals (Now with Tracking and IMU Data)
figure('Position', [100, 50, 1200, 900]);

% Plot 1: RTT Scatter
subplot(4,1,1);
plot(timestamps, rtt_ms, '.k');
title('Latency over Time (Erratic Load)');
ylabel('RTT (ms)');
grid on;

% Plot 2: RTT Distribution
subplot(4,1,2);
histogram(valid_rtt, 50);
title('Latency Distribution');
ylabel('Count');

% Plot 3: Mechanical Tracking (Attitude Yaw vs Cmd Speed)
subplot(4,1,3);
yyaxis left;
plot(timestamps, att_yaw_log, 'b-', 'LineWidth', 1.5);
ylabel('Actual Attitude Angle (deg)');
ylim([-180 180]); 
yyaxis right;
plot(timestamps, cmd_yaw_log, 'r-', 'LineWidth', 1);
ylabel('Commanded Speed (deg/s)');
ylim([-380 380]);
title('RS 2 Yaw Axis: Command Input vs. Physical Response');
grid on;
legend('Actual Position', 'Commanded Speed', 'Location', 'best');

% Plot 4: IMU Raw Accelerometer Data
subplot(4,1,4);
plot(timestamps, ax_log, 'r', 'DisplayName', 'Accel X'); hold on;
plot(timestamps, ay_log, 'g', 'DisplayName', 'Accel Y');
plot(timestamps, az_log, 'b', 'DisplayName', 'Accel Z');
title('MPU6050 Accelerometer Response');
xlabel('Time (s)');
ylabel('Raw Accel (LSB)');
grid on;
legend('Location', 'best');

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