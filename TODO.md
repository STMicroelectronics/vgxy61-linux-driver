Todo list of think to be done in driver

* Add 75 fps for v5661
* Controls
   * V4L2\_CID\_EXPOSURE : unit is in ms
   * V4L2\_CID\_GAIN : fix point 8.8 gain
      * 1.0x => 0x0001000
      * 1.5x => 0x0001800
      * ...
   * new control for long/short ratio

     => remove V4L2\_CID\_EXPO\_LONG and V4L2\_CID\_EXPO\_SHORT ?

   * new control to enable/disable pwl encoding
   * new control for hdr mode (merge, lnearize, long only, subtraction)
   * new control for pattern generator
   * new control(s) to handle gpio / strobe / edge placement
    * see V4L2\_CID\_ILLUMINATORS\_1 / V4L2\_CID\_ILLUMINATORS\_2
* Others very advance controls
   * multi context
   * master slave
   * ghost
   * temperature

