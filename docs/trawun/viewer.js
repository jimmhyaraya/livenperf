// TRAWÜN: simple 3D view of the design model (model/trawun.glb, from the Layout model of 21 Dec).
// Drag to rotate, pinch or scroll to zoom. Colour buttons recolour the printed parts.
import * as THREE from "three";
import { OrbitControls } from "three/addons/controls/OrbitControls.js";
import { GLTFLoader } from "three/addons/loaders/GLTFLoader.js";
import { RoomEnvironment } from "three/addons/environments/RoomEnvironment.js";

const box = document.getElementById("viewer");
const msg = box.querySelector(".msg");
const say = (en, es) => { msg.innerHTML = `<span lang="en">${en}</span><span lang="es">${es}</span>`; msg.hidden = false; };

// colour roles of the printed parts (model/roles.json, from the design model's parts list)
const DEFAULT = { exterior: "#e9e2cf", detalles: "#4a4d50", interior: "#4a4d50", perillas: "#4a4d50", "teclas-negras": "#e5602a", gomas: "#e5602a" };
const CASES = [
  { en: "Natural white", es: "Blanco natural", c: "#e9e2cf", t: "#4a4d50" },
  { en: "Mint", es: "Menta", c: "#19d3b5", t: "#3a3d42" },
  { en: "Graphite", es: "Grafito", c: "#4a4d50", t: "#e9e2cf" },
  { en: "Black", es: "Negro", c: "#1c1c1e", t: "#e9e2cf" },
  { en: "Mustard", es: "Mostaza", c: "#e0a526", t: "#3a3d42" },
  { en: "Sky blue", es: "Celeste", c: "#7fb4d9", t: "#23262b" },
];
const ACCENTS = [
  { en: "Orange", es: "Naranjo", c: "#e5602a" },
  { en: "Black", es: "Negro", c: "#1f2023" },
];

let renderer;
try {
  renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true });
} catch (e) {
  say("3D is not available in this browser. The pictures below show the same model.", "La vista 3D no está disponible en este navegador. Las imágenes de abajo muestran el mismo modelo.");
}

if (renderer) {
  renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
  renderer.toneMapping = THREE.ACESFilmicToneMapping;
  renderer.toneMappingExposure = 1.0;
  renderer.shadowMap.enabled = true;
  renderer.shadowMap.type = THREE.PCFSoftShadowMap;

  const scene = new THREE.Scene();
  const pmrem = new THREE.PMREMGenerator(renderer);
  scene.environment = pmrem.fromScene(new RoomEnvironment(), 0.04).texture;

  const camera = new THREE.PerspectiveCamera(32, 16 / 10, 0.01, 100);
  const controls = new OrbitControls(camera, renderer.domElement);
  controls.enableDamping = true;
  controls.enablePan = false;
  controls.maxPolarAngle = Math.PI * 0.52;

  const key = new THREE.DirectionalLight(0xffffff, 1.9);
  key.castShadow = true;
  key.shadow.mapSize.set(2048, 2048);
  key.shadow.bias = -0.0004;
  scene.add(key, key.target);
  scene.add(new THREE.HemisphereLight(0xffffff, 0x2a434b, 0.25));

  const mats = {};
  const groups = {};
  let size = 1, centre = new THREE.Vector3();

  const resize = () => {
    const w = box.clientWidth, h = box.clientHeight;
    renderer.setSize(w, h, false);
    camera.aspect = w / h;
    camera.updateProjectionMatrix();
  };

  const view = (name) => {
    const d = size * 1.4;
    const dirs = { front: [0.55, 0.62, 1], back: [-0.6, 0.5, -1], top: [0, 1, 0.12], open: [0.1, 1, 0.45] };
    const v = new THREE.Vector3(...dirs[name]).normalize().multiplyScalar(d);
    camera.position.copy(centre).add(v);
    controls.target.copy(centre);
    const inside = name === "open";
    for (const g of ["tapa", "electronica-tapa"]) if (groups[g]) groups[g].visible = !inside;
    controls.update();
    document.querySelectorAll("#pick-view button").forEach((b) => b.setAttribute("aria-pressed", b.dataset.view === name));
  };

  const paint = (which, hex) => { if (mats[which]) mats[which].color.set(hex); };

  const buttons = (holder, list, onPick) => {
    list.forEach((o, i) => {
      const b = document.createElement("button");
      b.type = "button";
      b.innerHTML = `<i style="background:${o.c}"></i><span lang="en">${o.en}</span><span lang="es">${o.es}</span>`;
      b.setAttribute("aria-pressed", i === 0);
      b.addEventListener("click", () => {
        holder.querySelectorAll("button").forEach((x) => x.setAttribute("aria-pressed", x === b));
        onPick(o);
      });
      holder.appendChild(b);
    });
  };

  const start = (gltf, roles) => {
    const model = gltf.scene;
    model.traverse((o) => {
      if (o.name && !groups[o.name]) groups[o.name] = o;
      if (!o.isMesh) return;
      o.castShadow = true;
      o.receiveShadow = true;
      for (const m of Array.isArray(o.material) ? o.material : [o.material]) {
        // the model stores its sRGB colours as linear values: read the colour from the material name
        if (/^#[0-9a-f]{3,6}$/i.test(m.name)) m.color.set(m.name);
        m.roughness = m.name === "#10202e" ? 0.15 : m.name === "#c8a06a" ? 0.8 : 0.62;
        m.metalness = 0;
        m.flatShading = true;
        m.envMapIntensity = 0.7;
      }
    });
    for (const id in roles) {
      const node = model.getObjectByName(THREE.PropertyBinding.sanitizeNodeName(id)) || groups[id];
      if (!node) continue;
      node.traverse((o) => {
        if (!o.isMesh || Array.isArray(o.material)) return;
        const r = roles[id];
        if (!mats[r]) { mats[r] = o.material.clone(); if (DEFAULT[r]) mats[r].color.set(DEFAULT[r]); }
        o.material = mats[r];
      });
    }
    for (const g of ["futura", "cables"]) if (groups[g]) groups[g].visible = false;

    const bb = new THREE.Box3().setFromObject(model);
    size = bb.getSize(new THREE.Vector3()).length();
    centre = bb.getCenter(new THREE.Vector3());
    scene.add(model);

    const floor = new THREE.Mesh(new THREE.PlaneGeometry(size * 6, size * 6), new THREE.ShadowMaterial({ opacity: 0.35 }));
    floor.rotation.x = -Math.PI / 2;
    floor.position.set(centre.x, bb.min.y - size * 0.001, centre.z);
    floor.receiveShadow = true;
    scene.add(floor);

    key.position.copy(centre).add(new THREE.Vector3(0.5, 1.4, 0.8).multiplyScalar(size));
    key.target.position.copy(centre);
    const s = size * 0.75;
    Object.assign(key.shadow.camera, { left: -s, right: s, top: s, bottom: -s, near: size * 0.1, far: size * 4 });
    key.shadow.camera.updateProjectionMatrix();

    camera.near = size / 200; camera.far = size * 20;
    controls.minDistance = size * 0.5; controls.maxDistance = size * 3.5;

    // same rule as the colour configurator: light case on dark petrol, dark case on a light background
    const backdrop = (hex) => { const h = {}; new THREE.Color(hex).getHSL(h, THREE.SRGBColorSpace); box.classList.toggle("light", h.l <= 0.42); };
    buttons(document.getElementById("pick-case"), CASES, (o) => { backdrop(o.c); paint("exterior", o.c); for (const r of ["detalles", "interior", "perillas"]) paint(r, o.t); });
    buttons(document.getElementById("pick-acc"), ACCENTS, (o) => { paint("teclas-negras", o.c); paint("gomas", o.c); });
    document.querySelectorAll("#pick-view button").forEach((b) => b.addEventListener("click", () => view(b.dataset.view)));

    box.querySelector("img.fallback")?.remove();
    msg.hidden = true;
    box.appendChild(renderer.domElement);
    resize();
    view("front");
    new ResizeObserver(resize).observe(box);
    window.__trawun = { view, camera, controls, centre, size };
    renderer.setAnimationLoop(() => { controls.update(); renderer.render(scene, camera); });
  };

  const failed = () => say("The 3D model could not be loaded. The pictures below show the same model.", "No se pudo cargar el modelo 3D. Las imágenes de abajo muestran el mismo modelo.");
  Promise.all([
    new GLTFLoader().loadAsync("model/trawun.glb"),
    fetch("model/roles.json").then((r) => r.json()),
  ]).then(([gltf, roles]) => start(gltf, roles)).catch(failed);
}
