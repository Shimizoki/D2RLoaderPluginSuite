# Fast Load

Loading screens of D2R advance once per frame, so VSync makes them longer. This presents without waiting for the
display while a loading screen shows. In play your VSync setting stays in force. With VSync already off it changes
nothing, and a frame rate cap still applies.

During a load the picture can tear. Each load writes a line to `fast-load.log` in the plugin data folder
(`d2rloader\plugin-data\<mod>\shimizoki-fast-load\`): its length, the frames and what was done to them.
