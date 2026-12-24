using NUnit.Framework;
namespace VeloSim.Tests;
public class NativeAbiTests
{
    [Test] public void NativeTicksCountOnlySuccessfulAtomicDrivesAndRespectDisposal()
    {
        var design = new IrDesign([new("clk", new FourStateWord(1))], []);
        var simulation = new Simulation(design);
        Assert.That(simulation.Ticks, Is.Zero);
        simulation.Drive(new Dictionary<string, FourStateWord>());
        Assert.That(simulation.Ticks, Is.EqualTo(1));
        Assert.Throws<ArgumentException>(() => simulation.Drive(new Dictionary<string, FourStateWord> { ["clk"] = new(2) }));
        Assert.That(simulation.Ticks, Is.EqualTo(1));
        simulation.Dispose(); Assert.Throws<ObjectDisposedException>(() => _ = simulation.Ticks);
    }
    [Test] public void DriveAcceptsAnyDictionaryAndReusedInputsDoNotAllocate()
    {
        using var simulation = new Simulation(new IrDesign([new("clk", new FourStateWord(1)), new("q", new FourStateWord(8))], []));
        var updates = new Dictionary<string, FourStateWord> { ["q"] = new(8, 5), ["clk"] = new(1, 1) };
        simulation.Drive(new System.Collections.ObjectModel.ReadOnlyDictionary<string, FourStateWord>(updates));
        Assert.That(simulation.Read("q"), Is.EqualTo(new FourStateWord(8, 5))); Assert.That(simulation.Read("clk"), Is.EqualTo(new FourStateWord(1, 1)));
        for (int i = 0; i < 100; i++) simulation.Drive(updates);
        long before = GC.GetAllocatedBytesForCurrentThread();
        for (int i = 0; i < 1000; i++) simulation.Drive(updates);
        Assert.That(GC.GetAllocatedBytesForCurrentThread() - before, Is.LessThan(1000));
    }
}
