# Fast Load

Loading screens of D2R advance once per frame, so VSync and a frame rate cap make them longer. While a loading
screen shows, this presents without waiting for the display and takes the game's frame rate cap off. That also covers
the screens while the game starts and after Save and Exit. In play your VSync and cap settings stay in force.

The cap is only lifted on D2R build 95032. On another build the plugin leaves it alone, and the VSync part still
works. A cap set outside the game, such as in the graphics driver, stays. Your saved setting is never changed.

During a load the picture can tear. Each load writes a line to `fast-load.log` in the plugin data folder
(`d2rloader\plugin-data\<mod>\shimizoki-fast-load\`): its length, the frames and what was done to them.
