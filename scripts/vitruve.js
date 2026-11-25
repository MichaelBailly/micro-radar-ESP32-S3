#!/usr/bin/env node
/**
 * vitruve.js — pose the Vitruve guy through his HTTP API.
 *
 * Usage:
 *   node vitruve.js <pose> [host]
 *   node vitruve.js --custom [host] --left-arm <deg> [--right-arm <deg>] [--left-leg <deg>] [--right-leg <deg>]
 *   node vitruve.js --list
 *
 * host: IP or hostname of the device (default: env VITRUVE_HOST or "vitruve.local").
 *
 * Angles are in degrees; the device wraps them to 0-359 and snaps them to
 * multiples of 15. Calling the API once stops the automatic animation.
 */

const POSES = {
  // The classic Leonardo pose: arms horizontal, legs slightly spread.
  vitruve:   { leftArm: 0,   rightArm: 0,   leftLeg: 0,   rightLeg: 0 },

  // Star shape, mid-jump.
  'jumping-jack': { leftArm: 45, rightArm: 315, leftLeg: 15, rightLeg: 345 },

  // Arms straight up in the air, pure joy.
  celebrate: { leftArm: 30,  rightArm: 330, leftLeg: 0,   rightLeg: 0 },

  // Saturday Night Fever: one arm to the sky, one to the hip, hip out.
  disco:     { leftArm: 60,  rightArm: 180, leftLeg: 345, rightLeg: 15 },

  // One arm up and out, the other tucked towards the face.
  dab:       { leftArm: 45,  rightArm: 75,  leftLeg: 0,   rightLeg: 345 },

  // Flying pose: both arms forward, legs trailing.
  superman:  { leftArm: 90,  rightArm: 270, leftLeg: 345, rightLeg: 15 },

  // Arms reaching forward, stiff legs. Braaains.
  zombie:    { leftArm: 285, rightArm: 75,  leftLeg: 0,   rightLeg: 0 },

  // Mid-stride: arms and legs in opposition.
  runner:    { leftArm: 120, rightArm: 240, leftLeg: 30,  rightLeg: 330 },

  // Tree pose: hands joined above the head, one leg raised sideways.
  yoga:      { leftArm: 45,  rightArm: 315, leftLeg: 0,   rightLeg: 75 },

  // Right arm raised high in a friendly hello.
  wave:      { leftArm: 0,   rightArm: 300, leftLeg: 0,   rightLeg: 0 },

  // Take a bow: both arms swept low and wide.
  bow:       { leftArm: 300, rightArm: 60,  leftLeg: 15,  rightLeg: 345 },

  // Arms pinned down, one leg kicked out. Mid-riverdance.
  riverdance:{ leftArm: 270, rightArm: 90,  leftLeg: 0,   rightLeg: 45 },
};

const DEFAULT_HOST = process.env.VITRUVE_HOST || 'vitruve.local';
const PORT = 4040;

function printUsage() {
  console.log(`Pose the Vitruve guy through his HTTP API.

Usage:
  node vitruve.js <pose> [host]
  node vitruve.js --custom [host] --left-arm <deg> [--right-arm <deg>] [--left-leg <deg>] [--right-leg <deg>]
  node vitruve.js --list

Arguments:
  pose   Name of a predefined pose (see below).
  host   Device IP or hostname. Default: VITRUVE_HOST env var or "${DEFAULT_HOST}".

Options:
  --custom           Set individual limb angles instead of a named pose.
  --left-arm <deg>   Left arm angle (0-359, snapped to a multiple of 15).
  --right-arm <deg>  Right arm angle.
  --left-leg <deg>   Left leg angle.
  --right-leg <deg>  Right leg angle.
  --list             List the available poses and exit.

Notes:
  Angles wrap around (360 = 0) and are rounded to the nearest multiple of 15.
  The first API call stops the automatic animation; power-cycle to restore it.

Available poses:`);
  for (const [name, p] of Object.entries(POSES)) {
    console.log(
      `  ${name.padEnd(14)} arms ${String(p.leftArm).padStart(3)}/${String(p.rightArm).padStart(3)}` +
      `  legs ${String(p.leftLeg).padStart(3)}/${String(p.rightLeg).padStart(3)}`
    );
  }
  console.log(`\nExamples:
  node vitruve.js disco
  node vitruve.js dab 192.168.1.42
  VITRUVE_HOST=192.168.1.42 node vitruve.js superman
  node vitruve.js --custom 192.168.1.42 --left-arm 90 --right-leg 180`);
}

function parseArgs(argv) {
  const positional = [];
  const custom = { custom: false };
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    switch (a) {
      case '--list':
        return { list: true };
      case '--custom':
        custom.custom = true;
        break;
      case '--left-arm':
        custom.leftArm = Number(argv[++i]);
        break;
      case '--right-arm':
        custom.rightArm = Number(argv[++i]);
        break;
      case '--left-leg':
        custom.leftLeg = Number(argv[++i]);
        break;
      case '--right-leg':
        custom.rightLeg = Number(argv[++i]);
        break;
      case '-h':
      case '--help':
        return { help: true };
      default:
        if (a.startsWith('--')) {
          throw new Error(`Unknown option: ${a}`);
        }
        positional.push(a);
    }
  }
  return { positional, custom };
}

async function sendPose(host, angles) {
  const params = new URLSearchParams();
  if (angles.leftArm !== undefined) params.set('left-arm', String(angles.leftArm));
  if (angles.rightArm !== undefined) params.set('right-arm', String(angles.rightArm));
  if (angles.leftLeg !== undefined) params.set('left-leg', String(angles.leftLeg));
  if (angles.rightLeg !== undefined) params.set('right-leg', String(angles.rightLeg));

  const url = `http://${host}:${PORT}/vitruve`;
  const res = await fetch(url, {
    method: 'POST',
    headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
    body: params.toString(),
  });

  const text = await res.text();
  if (!res.ok) {
    throw new Error(`Device returned HTTP ${res.status}: ${text}`);
  }
  return text;
}

async function main() {
  const args = parseArgs(process.argv.slice(2));

  if (args.help || args.list) {
    printUsage();
    process.exit(0);
  }

  let host = DEFAULT_HOST;
  let angles;
  let label;

  if (args.custom && args.custom.custom) {
    const { custom, positional } = args;
    if (positional.length > 0) host = positional[0];
    angles = {};
    for (const key of ['leftArm', 'rightArm', 'leftLeg', 'rightLeg']) {
      if (custom[key] !== undefined) {
        if (!Number.isFinite(custom[key])) {
          throw new Error(`Invalid angle for ${key}: not a number`);
        }
        angles[key] = custom[key];
      }
    }
    if (Object.keys(angles).length === 0) {
      throw new Error('--custom needs at least one limb angle (e.g. --left-arm 90)');
    }
    label = 'custom pose';
  } else {
    const { positional } = args;
    if (positional.length === 0) {
      printUsage();
      process.exit(0);
    }
    const poseName = positional[0];
    if (positional.length > 1) host = positional[1];
    const pose = POSES[poseName];
    if (!pose) {
      throw new Error(`Unknown pose "${poseName}". Run with --list to see the available poses.`);
    }
    angles = pose;
    label = `pose "${poseName}"`;
  }

  console.log(`Sending ${label} to ${host}...`);
  const reply = await sendPose(host, angles);
  console.log(`Applied: ${reply}`);
}

main().catch((err) => {
  console.error(`Error: ${err.message}`);
  process.exit(1);
});
