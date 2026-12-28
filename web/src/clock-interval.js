function clockInterval(ms) {
  const whole = Math.ceil(ms);
  if (!(ms >= 1 && whole <= 4294967295))
    throw Error('TaskInterval: use an interval from 1 to 4294967295 ms');
  return whole;
}
