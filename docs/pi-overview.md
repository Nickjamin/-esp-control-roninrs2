# Pi 5 & ZeroCam FishEye

## File Overview

| Name | Function | 
|---|---|
|calibrate.py | Used to get the distortion of the fish eye lens, creates fisheye_calibration.npz with results. NOTE: should be run in a VNC session to allow visuals |
| track_aruco.py | lets you see the camera feed real time and if it recognises ArUco markers. Displays the FPS and if used with the --marker-size xx argument it will show the offsets in x, y and z. NOTE: Needs to be run in VNC session to allow visuals |
| minimal_repro.py | Used initially to check that creating a window in the VNC session and connecting to the camera worked. Generally not needed |
| fisheye_calibration.npz | Output from running calibrate.py, used by vision.py to undo the distortion |
| main.py | Called initially to start the tracking stack, starts vision.py and then uses control.py, usb.py. Also needs config.py |
| vision.py | Does the computer vision recognition of ArUco markers, outputs to the stdout stream continuously. Has commented out code for running a visual window in real time, but hasn't been tested in the latest uses.|
| control.py | Used by main.py to calculate angular velocity for pan (yaw/x) and tilt (pitch/y) axes in degrees per second using a Proportional-Derivative (PD) controller., to adjust algorithms or calculations use this file, but to adjust variables use config.py |
| usb.py | Used by main.py to package and send of the speed commands |
| config.py | referenced by the other files for variables that might need adjusting. For Example: marker size (very important to update), kp, kd, max speed, dead zone, serial port |


## Accessing the Pi
The Pi is accessible over ssh. Either using Ethernet or by connecting to the pi's WiFi. 
```
# over wifi
ssh benny@10.42.0.1

# over ethernet
ssh benny@vision-driver
# or
ssh benny@vision-driver.local
```

As the Pi runs headless it doesn't support any graphics initially. But using a VNC over ssh allows it to create a graphical virtual window. As I was running Fedora Kinoite on my laptop I used TigerVNC. TigerVNC or TightVNC should work fine on WindowsOS. 
```
# In the terminal establish ssh connection and setup up for VNC session
ssh -L 5901:localhost:5901 benny@10.42.0.1
# or 
ssh -L 5901:localhost:5901 benny@gimbal-vision

# Then for the VNC Server use
localhost:5901
```

|Account | Username | Password |
|---|---| ---|
| Pi 5 | benny | benny |
| VNC | localhost:5901 | 123123 |

## Using the Files
The following are some simple common commands for using the terminal. Most commands support autocomplete for directory and file names. (directory = folder)

#### View the current directory (folder)
```
ls
```

#### To move about
```
# cd "folder name"
cd gimbal-vision/
```

#### Open and edit files 
(from the current directory, using the nano editor).  
Once in nano press 'ctrl' + 'x' to exit, press 'y' to save changes, press 'enter' to save using the same file name
```
# nano "file name"
nano main.py
```


#### Activate venv  
(virtual environment - used to separate dependencies, needed to run main.py)
```
# make sure you're in ~/gimbal-vision
source venv/bin/activate

# should make
benny@vision-driver:~/gimbal-vision $ 
# change to 
(venv) benny@vision-driver:~/gimbal-vision $ 
```

If a venv doesn't exist run the following commands to install the dependencies
```
sudo apt install python3-opencv python3-picamera2  
pip install pyserial	# inside the venv
```


#### Run files
Most files will have a description of how to use them at the beginning. Especially the stand alone ones.
```
# python3 "file name" --additional-arguments
python3 calibrate.py
python3 track_aruco.py --marker-size 60
python3 main.py
```

#### Cancel (stop) a running file
press 'ctrl' + 'c'

#### Copy files  
(between computers over ssh, run on the laptop)
```
# scp "source":path "destination":path  

# moving file from pi to laptop 
scp benny@10.42.0.1:~/gimbal-vision/config.py /var/home/burgerking/Documents/

# copy file to the pi
scp test.py benny@10.42.0.1:~/gimbal-vision/

# copy all .py and .npz files over
scp benny@10.42.0.1:gimbal-vision/*.{py,npz} esp-control-roninrs2/pi-vision/
```
An alternative if updating a whole folder is rsync (used in nearly the same way as scp). This works by only updating the changes and can use compression `-avz`.
If doing substantial development on the pi then using vs codes abilty to ssh into the pi might make the work flow eaiser.

#### Remove (delete) files
```
rm test.py
```

#### Shutdown the Pi
```
sudo poweroff
```

## testMarker.py

A simple script was created for moving an aruco marker in 3 distict ways. This requires a venv as well. I've created it in the aruco-scripts folder.
```
python3 -m venv .venv
source .venv/bin/activate
pip install opencv-contrib-python pygame numpy
```


## Potential Improvements

- The camera could be swapped out but the code is built for the ZeroCam FishEye and would probably break at first.
- The passing of json msgs from vision.py to main.py goes through stdout. This could be improved and made more robust.
- main.py could be wrapped in a systemd service and made to start on boot.
- make use of the esp return package that it automatically sends to verify the original package was sent and received. And also to log data for analysis later. (use ACK from ESP)
