// spill-pointers gives _emscripten_wasm_worker_initialize an epilogue that puts back the
// stack pointer it had on entry, which is the main thread's, so workers would run on the
// main stack. Move onto the worker's own stack first, so the epilogue restores that one
if (ENVIRONMENT_IS_WASM_WORKER)
{
	var hxcppWasmWorkerInitializeRuntime = _wasmWorkerInitializeRuntime;
	_wasmWorkerInitializeRuntime = () =>
	{
		var initialize = __emscripten_wasm_worker_initialize;
		__emscripten_wasm_worker_initialize = (id, stackLowestAddress, stackSize) =>
		{
			__emscripten_stack_restore(stackLowestAddress + stackSize);
			initialize(id, stackLowestAddress, stackSize);
		};
		hxcppWasmWorkerInitializeRuntime();
	};
}
