// Application-owned output lifetime barrier. No synthesis or PCM processing.
const LIMIT = 2500;
const nextTurn = () => new Promise(resolve => setTimeout(resolve, 0));
export function bounded(promise, millis = LIMIT, label = 'audio shutdown') {
  let timer;
  return Promise.race([Promise.resolve(promise), new Promise((_, reject) => {
    timer = setTimeout(() => reject(Error(label + ' timed out')), millis);
  })]).finally(() => clearTimeout(timer));
}
export function finishWorklet(renderer) {
  if (renderer._disposeTask) return renderer._disposeTask;
  renderer._closing = true;
  renderer._disposeTask = (async () => {
    const node = renderer._node, ctx = node.context, start = performance.now();
    const deadline = start + LIMIT;
    const remaining = () => Math.max(1, deadline - performance.now());
    let silent, terminal;
    const fault = new Promise((_, reject) => {
      renderer._shutdownFault = () => reject(Error('AudioWorklet processor failed during shutdown'));
    });
    node.addEventListener('processorerror', renderer._shutdownFault);
    try {
      // A disconnected/paused node must get a render turn to return false too.
      silent = ctx.createGain(); silent.gain.value = 0;
      node.connect(silent); silent.connect(ctx.destination);
      if (ctx.state === 'suspended') await bounded(ctx.resume(), remaining(), 'audio shutdown resume');
      if (ctx.state !== 'running') throw Error('AudioContext not running at shutdown');
      terminal = await bounded(Promise.race([renderer._request({type: 'dispose'}), fault]), remaining());
      if (!terminal || !Number.isFinite(terminal.frame) || terminal.rate !== ctx.sampleRate ||
          !Number.isInteger(terminal.quantum) || terminal.quantum <= 0)
        throw Error('AudioWorklet termination was not confirmed');
      const endFrame = terminal.frame + terminal.quantum;
      // Completion depends on the audio clock, not a fixed wall-clock sleep.
      while (Math.round(ctx.currentTime * ctx.sampleRate) < endFrame) {
        if (ctx.state !== 'running' || performance.now() >= deadline)
          throw Error('AudioWorklet terminal render clock timed out');
        await nextTurn();
      }
      renderer.lastDisposal = {confirmed: true, terminalFrame: terminal.frame,
        observedFrame: Math.round(ctx.currentTime * ctx.sampleRate), quantum: terminal.quantum,
        millis: performance.now() - start};
      renderer.setState('disposed');
      return renderer.lastDisposal;
    } catch (error) {
      renderer.lastDisposal = {confirmed: false, millis: performance.now() - start, error: String(error)};
      throw error;
    } finally {
      node.removeEventListener('processorerror', renderer._shutdownFault);
      renderer._shutdownFault = null;
      silent?.disconnect();
      node.disconnect();
      node.port.onmessage = null; node.port.close();
      renderer.onprogress = renderer.onstatechange = null;
      for (const complete of Object.values(renderer._completerMap))
        complete.cancel?.(Error('Audio output disposed'));
      renderer._completerMap = {};
    }
  })();
  return renderer._disposeTask;
}
export async function closeOutput(owner) {
  const renderer = owner.renderer, ctx = owner.ctx, gain = owner.gain;
  const capture = owner.captureSink, delay = owner.captureDelay;
  owner.renderer = owner.ctx = owner.gain = owner.captureSink = owner.captureDelay = null;
  if (renderer && owner.progressListener) renderer.removeEventListener('progress', owner.progressListener);
  owner.progressListener = null;
  if (owner.priorityRenderer && owner.priorityProgressListener)
    owner.priorityRenderer.removeEventListener('progress', owner.priorityProgressListener);
  owner.priorityRenderer = owner.priorityProgressListener = null;
  const start = performance.now(); let error, terminal;
  try { if (renderer) terminal = await renderer.dispose(); }
  catch (e) { error = e; }
  finally {
    renderer?.disconnect(); gain?.disconnect(); delay?.disconnect();
    if (capture) { capture.stream.getTracks().forEach(track => track.stop()); capture.disconnect(); }
    if (ctx && ctx.state !== 'closed') {
      try { await bounded(ctx.close(), LIMIT, 'AudioContext close'); }
      catch (e) { error ||= e; }
    }
    owner.lastOutputRelease = {confirmed: !error, hadOutput: !!ctx, millis: performance.now() - start,
      ...(terminal ? {terminal} : {}), ...(error ? {error: String(error)} : {})};
  }
  if (error) throw error;
  return owner.lastOutputRelease;
}
