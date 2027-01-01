Brood Swarm v40 for Ubuntu 24.04 LTS, x86-64

You need your own Settlers II Gold DATA and GFX. They are not included.
Allow about 1 GB for extraction and installation. Use a Linux filesystem.
Install the runtime dependencies if needed in a terminal with

sudo apt install python3 python3-tk libsdl2-2.0-0 libsdl2-mixer-2.0-0 libminiupnpc17 liblua5.3-0 libsamplerate0 libgl1 libgl1-mesa-dri

Extract the archive. Open a terminal in the extracted folder and run

  sh ./Install-Brood.sh

Select the existing RTTR folder or the folder containing DATA and GFX.
Select a new destination outside both the source and the extracted installer.
Use your regular account. Do not use sudo for the installer or game.
Alternatively run

  sh ./Install-Brood.sh --source "/path/to/RTTR" --destination "$HOME/Games/Brood-v40"

Start with

  "$HOME/Games/Brood-v40/Play-Brood.sh"

Adjust the path if you chose another destination. Always use this launcher to
keep saves and settings in UserData. Back up UserData before deleting the
installed folder. You can remove the extracted installer after installation.
For Map Generator V2 open the map selection screen, then the random map
generator and click V2. See SOURCE.txt and the licenses in the installed game.
