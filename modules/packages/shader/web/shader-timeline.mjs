/** A shader's `time`, in seconds. It gains `rate` of them in each second that passes between
 * two frames, so a changed rate goes on from the value `time` has reached. */
export class Timeline {
  time=0;
  rate=1;
  #last=null;
  /** The time of a frame at `now`, in milliseconds. */
  advance(now){
    if(this.#last!==null)this.time+=Math.max(0,now-this.#last)/1000*this.rate;
    this.#last=now;
    return this.time;
  }
  /** Until the next frame, no time passes. */
  hold(){this.#last=null;}
}
