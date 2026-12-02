// Ghidra headless script: export decompiled functions to a UTF-8 C-like file.
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileOptions;
import ghidra.app.decompiler.DecompileResults;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import java.io.File;
import java.io.PrintWriter;
import java.nio.charset.StandardCharsets;

public class ExportDecompilation extends ghidra.app.script.GhidraScript {
    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length != 1) {
            throw new IllegalArgumentException("Expected one output-file argument.");
        }

        File outputFile = new File(args[0]);
        File parent = outputFile.getParentFile();
        if (parent != null && !parent.mkdirs() && !parent.isDirectory()) {
            throw new IllegalStateException("Could not create output directory: " + parent);
        }

        DecompInterface decompiler = new DecompInterface();
        decompiler.setOptions(new DecompileOptions());
        decompiler.toggleCCode(true);
        decompiler.toggleSyntaxTree(false);
        if (!decompiler.openProgram(currentProgram)) {
            throw new IllegalStateException("Ghidra could not open the current program.");
        }

        try (PrintWriter writer = new PrintWriter(outputFile, StandardCharsets.UTF_8)) {
            FunctionIterator functions = currentProgram.getFunctionManager().getFunctions(true);
            int count = 0;
            while (functions.hasNext() && !monitor.isCancelled() && count < 800) {
                Function function = functions.next();
                String safeName = function.getName().replace("*/", "* /").replace("\n", " ");
                writer.println("\n/* ============================================================ */");
                writer.println("/* Function: " + safeName + " @ " + function.getEntryPoint() + " */");
                writer.println("/* ============================================================ */");
                try {
                    DecompileResults result = decompiler.decompileFunction(function, 25, monitor);
                    if (result != null && result.decompileCompleted()
                            && result.getDecompiledFunction() != null) {
                        writer.println(result.getDecompiledFunction().getC());
                    } else {
                        String error = result == null ? "No result returned" : result.getErrorMessage();
                        writer.println("/* Decompilation failed: " + error.replace("*/", "* /") + " */");
                    }
                } catch (Exception error) {
                    writer.println("/* Decompilation exception: " + error.getClass().getSimpleName() + " */");
                }
                count++;
            }
            writer.println("\n/* Exported function count: " + count + " */");
            if (count >= 800) {
                writer.println("/* Export limit reached; larger binaries may need a custom run. */");
            }
        } finally {
            decompiler.dispose();
        }
    }
}
