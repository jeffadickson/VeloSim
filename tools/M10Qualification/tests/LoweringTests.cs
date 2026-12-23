using NUnit.Framework;
using Qualification;

namespace QualificationTests;

public class LoweringTests
{
    [Test]
    public async Task PreserveMissingGenerationAndRejectDuplicates()
    {
        var root=Directory.CreateTempSubdirectory("shape-test-").FullName;
        try
        {
            var sources=Directory.CreateDirectory(Path.Combine(root,"t")).FullName;
            var driver=Path.Combine(sources,"t_sample.py");
            File.WriteAllText(driver,"# no compile");
            File.WriteAllText(Path.Combine(root,"input.vc"),"");
            var row=System.Text.Json.JsonSerializer.Serialize(new {
                id="t_sample",driver_sha256=Files.Hash(driver),kind="no-simulation",events=Array.Empty<object>()
            });
            var ledger=Path.Combine(root,"drivers.jsonl");
            var output=Path.Combine(root,"results");
            File.WriteAllText(ledger,row);
            Assert.That(await Lowering.Run(ledger,root,Environment.ProcessPath!,output),Is.Zero);
            using var groups=System.Text.Json.JsonDocument.Parse(File.ReadAllText(Path.Combine(output,"groups.json")));
            Assert.That(groups.RootElement.GetProperty("qualified").GetBoolean(),Is.False);
            var group=groups.RootElement.GetProperty("groups")[0];
            Assert.That(group.GetProperty("feature").GetString(),Is.EqualTo("no-generation"));
            Assert.That(group.GetProperty("outcomes").GetProperty("no-simulation")
                .GetProperty("examples")[0].GetString(),Is.EqualTo("t_sample"));
            Assert.That(File.ReadAllLines(Path.Combine(output,"profiles.jsonl")),Has.Length.EqualTo(1));
            File.AppendAllText(ledger,Environment.NewLine+row);
            Assert.ThrowsAsync<InvalidDataException>(()=>Lowering.Run(ledger,root,Environment.ProcessPath!,
                                   Path.Combine(root,"duplicate")));
        }
        finally { Directory.Delete(root,true); }
    }

    [Test]
    public void CountStagesIndependently()
    {
        var counts = Lowering.Read("""
            ignored diagnostic
            VSIM_LOWERING {"stage":"parse","counts":{"ForeachLoopStatement":2}}
            VSIM_LOWERING {"stage":"uhdm","counts":{"for":4,"row.size":2}}
            """);
        Assert.That(counts["parse.ForeachLoopStatement"], Is.EqualTo(2));
        Assert.That(counts["uhdm.for"], Is.EqualTo(4));
        Assert.That(counts["uhdm.row.size"], Is.EqualTo(2));
        Assert.That(counts["uhdm"], Is.EqualTo(1));
        Assert.That(counts["parse"], Is.EqualTo(1));
        const string parse = """VSIM_LOWERING {"stage":"parse","counts":{"LoopConstraint":1}}""";
        const string failed = """VSIM_LOWERING {"stage":"parse-error","counts":{}}""";
        Assert.That(Lowering.Read(parse)["parse.LoopConstraint"],Is.EqualTo(1));
        Assert.Throws<InvalidDataException>(()=>Lowering.Read(parse+"\n"+failed));
        Assert.Throws<InvalidDataException>(()=>Lowering.Read(parse+"\n"+parse));
        Assert.That(Lowering.Read("").Count, Is.Zero);
        Assert.That(Lowering.Read("""VSIM_LOWERING {"stage":"parse-error","counts":{}}"""),
                    Does.Not.ContainKey("uhdm"));
    }

    [TestCase("uhdm",1)]
    [TestCase("parse",0)]
    [TestCase("parse",-3)]
    [TestCase("unknown",1)]
    public void RejectInvalidEvidence(string stage,int count)
    {
        var line = "VSIM_LOWERING "+System.Text.Json.JsonSerializer.Serialize(new { stage, counts=new { x=count } });
        Assert.Throws<InvalidDataException>(()=>Lowering.Read(line));
    }

    [Test]
    public void DistinguishAbsentGraphFromOpaqueOrLoweredConstraints()
    {
        var counts = new Dictionary<string,int> { ["parse.LoopConstraint"]=2 };
        Assert.That(Lowering.Groups(counts),Does.Contain("joint.LoopConstraint.no-graph"));
        counts["uhdm"]=1;
        Assert.That(Lowering.Groups(counts),Does.Contain("joint.LoopConstraint.graph"));
        counts["uhdm.constraint.opaque"]=3;
        Assert.That(Lowering.Groups(counts),Does.Contain("joint.LoopConstraint.opaque-present"));
        counts["incomplete"]=1;
        Assert.That(Lowering.Groups(counts),Does.Contain("joint.LoopConstraint.incomplete"));
    }

    [Test]
    public void ReplayOnlyTheAdaptersGenerationCommand()
    {
        string[] args = ["./velosim_cc","--cc","--verilator-compat","--threads","1","--prefix","Vt","--Mdir",
                         "prior","-f","input.vc","--timing","t/t.v"];
        var replay = Lowering.Arguments(args,"new");
        Assert.That(replay,Is.EqualTo(new[] {"--cc","--verilator-compat","--threads","1","--prefix","Vt",
            "--Mdir","new","--print-lowering","-f","input.vc","--timing","t/t.v"}));
        Assert.That(Lowering.Arguments([..args[..11],"t/t.v"],"new"),Has.Length.EqualTo(12));
        Assert.That(Lowering.Arguments([..args[..11],"--no-timing","-v","library.v","-fno-inline",
            "--timescale","1ns/1ps","t/t.v"],"new"),Does.Contain("library.v"));
        Assert.Throws<InvalidDataException>(()=>Lowering.Arguments(["other",..args[1..]],"new"));
        Assert.That(replay,Does.Not.Contain("prior"));
        Assert.That(replay,Does.Contain("--print-lowering"));
        Assert.That(replay,Does.Contain("--timing"));
        Assert.Throws<InvalidDataException>(()=>Lowering.Arguments([..args,"--binary"],"new"));
        Assert.Throws<InvalidDataException>(()=>Lowering.Arguments([],"new"));
    }
}
