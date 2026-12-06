// the browser maps "#core/x.js" to the web editor's modules with an import map; node does the same with this hook
const CORE = new URL("../../editor/js/", import.meta.url).href;
export async function resolve(spec, ctx, next) {
  if (spec.startsWith("#core/")) return { url: CORE + spec.slice(6), shortCircuit: true };
  return next(spec, ctx);
}
