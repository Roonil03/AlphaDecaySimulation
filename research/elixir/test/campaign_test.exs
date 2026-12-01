defmodule CampaignTest do
  use ExUnit.Case

  defp fixture(cases) do
    dir = Path.join(System.tmp_dir!(), "identity-#{System.unique_integer([:positive])}")
    File.mkdir_p!(dir)
    on_exit(fn -> File.rm_rf!(dir) end)
    manifest = Path.join(dir, "input.json")
    File.write!(manifest, Jason.encode!(%{cases: cases}))
    {dir, [dir: dir, manifest: manifest, scheduler: "/missing", core: "unused"]}
  end

  defp assert_exited(pid) do
    # Ensure the child has exited before the launcher consumes its original
    # monitor message. A monitor installed here may legitimately see :noproc.
    witness = Process.monitor(pid)
    assert_receive {:DOWN, ^witness, :process, ^pid, _}, 5000
    refute Process.alive?(pid)
  end

  test "case-colliding IDs are rejected before either case is scheduled" do
    {dir, opts} = fixture([%{id: "Po212", request: %{}}, %{id: "po212", request: %{}}])
    assert {:error, _} = Campaign.start_monitored(Keyword.put(opts, :workers, 1))
    assert File.ls!(Path.join(dir, "results")) == []
    assert File.ls!(Path.join(dir, "attempts")) == []
    refute File.exists?(Path.join(dir, "events.jsonl"))
  end

  test "recovery checks stored result identity even with a succeeded event" do
    for journal <- ["", Jason.encode!(%{event: "succeeded", id: "one"}) <> "\n"] do
      {dir, opts} = fixture([%{id: "one", request: %{}}])
      File.mkdir_p!(Path.join(dir, "results"))
      File.write!(Path.join([dir, "results", "one.json"]), Jason.encode!(%{id: "other", response: %{}}))
      File.write!(Path.join(dir, "events.jsonl"), journal)
      assert {:error, _} = Campaign.start_monitored(opts)
      assert File.read!(Path.join(dir, "events.jsonl")) == journal
      assert File.ls!(Path.join(dir, "attempts")) == []
    end
  end

  test "recovery rejects malformed results and error-only records" do
    for content <- ["{", Jason.encode!(%{id: "one", error: "failed"})] do
      {dir, opts} = fixture([%{id: "one", request: %{}}])
      File.mkdir_p!(Path.join(dir, "results"))
      File.write!(Path.join([dir, "results", "one.json"]), content)
      assert {:error, _} = Campaign.start_monitored(opts)
      refute File.exists?(Path.join(dir, "events.jsonl"))
    end
  end

  test "completed campaign retains normal exit before launcher receives DOWN" do
    {dir, opts} = fixture([%{id: "one", request: %{}}])
    File.mkdir_p!(Path.join(dir, "results"))
    File.write!(Path.join([dir, "results", "one.json"]), Jason.encode!(%{id: "one", response: %{}}))
    {:ok, pid, ref} = Campaign.start_monitored(opts)
    assert_exited(pid)
    assert_receive {:DOWN, ^ref, :process, ^pid, :normal}, 5000
    assert File.read!(Path.join(dir, "events.jsonl")) =~ "complete"
  end

  test "immediate failure retains its actual exit reason" do
    {dir, opts} = fixture([%{id: "one", request: %{}}])
    File.mkdir_p!(Path.join(dir, "attempts"))
    File.write!(Path.join([dir, "attempts", "one.rejected"]), "rejected")
    {:ok, pid, ref} = Campaign.start_monitored(opts)
    assert_exited(pid)
    assert_receive {:DOWN, ^ref, :process, ^pid, {:attempts_exhausted, "one"}}, 5000
    refute File.exists?(Path.join(dir, "events.jsonl"))
  end

  test "pauses, resumes and preserves successful results on replay" do
    dir = Path.join(System.tmp_dir!(), "campaign-#{System.unique_integer([:positive])}")
    File.mkdir_p!(dir)
    on_exit(fn -> File.rm_rf!(dir) end)
    manifest = Path.join(dir, "input-manifest.json")
    File.write!(manifest, Jason.encode!(%{cases: [%{id: "one", request: %{schema_version: 1}}]}))
    scheduler = Path.join(dir, "scheduler")
    File.write!(scheduler, "#!/bin/sh\nprintf '[{\"id\":\"one\",\"response\":{\"schema_version\":1}}]'\n")
    File.chmod!(scheduler, 0o755)
    Campaign.pause(dir)
    {:ok, pid, ref} = Campaign.start_monitored(dir: dir, manifest: manifest, scheduler: scheduler, core: "unused")
    Process.sleep(300)
    refute File.exists?(Path.join([dir, "results", "one.json"]))
    Campaign.resume(dir)
    assert_receive {:DOWN, ^ref, :process, ^pid, :normal}, 5000
    result = File.read!(Path.join([dir, "results", "one.json"]))
    File.write!(Path.join(dir, "events.jsonl"), "{\"event\":\"started\",\"id\":\"one\"}
{\"event\":")
    {:ok, pid2, ref2} = Campaign.start_monitored(dir: dir, manifest: manifest, scheduler: "/missing", core: "unused")
    assert_receive {:DOWN, ^ref2, :process, ^pid2, :normal}, 5000
    assert File.read!(Path.join([dir, "results", "one.json"])) == result
    events = File.read!(Path.join(dir, "events.jsonl"))
    assert length(Regex.scan(~r/"event":"succeeded"/, events)) == 1
    assert events =~ "recovered"
    File.write!(Path.join(dir, "events.jsonl"), String.trim_trailing(events, "\n"))
    {:ok, pid3, ref3} = Campaign.start_monitored(dir: dir, manifest: manifest, scheduler: "/missing", core: "unused")
    assert_receive {:DOWN, ^ref3, :process, ^pid3, :normal}, 5000
    {:ok, pid4, ref4} = Campaign.start_monitored(dir: dir, manifest: manifest, scheduler: "/missing", core: "unused")
    assert_receive {:DOWN, ^ref4, :process, ^pid4, :normal}, 5000
  end
  test "retries an infrastructure crash and records attempts" do
    dir = Path.join(System.tmp_dir!(), "retry-#{System.unique_integer([:positive])}")
    File.mkdir_p!(dir)
    on_exit(fn -> File.rm_rf!(dir) end)
    manifest = Path.join(dir, "manifest.json")
    File.write!(manifest, Jason.encode!(%{cases: [%{id: "one", request: %{}}]}))
    scheduler = Path.join(dir, "scheduler")
    marker = Path.join(dir, "marker")
    File.write!(scheduler, "#!/bin/sh\nif [ ! -f '#{marker}' ]; then touch '#{marker}'; exit 1; fi\nprintf '[{\"id\":\"one\",\"response\":{}}]'\n")
    File.chmod!(scheduler, 0o755)
    {:ok, pid, ref} = Campaign.start_monitored(dir: dir, manifest: manifest, scheduler: scheduler, core: "unused")
    assert_receive {:DOWN, ^ref, :process, ^pid, :normal}, 5000
    assert Jason.decode!(File.read!(Path.join([dir, "attempts", "one.json"]))) == %{"count" => 2}
    assert File.exists?(Path.join([dir, "results", "one.json"]))
  end
  test "domain rejection is terminal and persists across restart" do
    dir = Path.join(System.tmp_dir!(), "reject-#{System.unique_integer([:positive])}")
    File.mkdir_p!(dir)
    on_exit(fn -> File.rm_rf!(dir) end)
    manifest = Path.join(dir, "manifest.json")
    File.write!(manifest, Jason.encode!(%{cases: [%{id: "one", request: %{}}]}))
    scheduler = Path.join(dir, "scheduler")
    File.write!(scheduler, "#!/bin/sh\nprintf '[{\"id\":\"one\",\"error\":\"bad input\",\"error_kind\":\"domain\"}]'\n")
    File.chmod!(scheduler, 0o755)
    {:ok, pid, ref} = Campaign.start_monitored(dir: dir, manifest: manifest, scheduler: scheduler, core: "unused")
    assert_receive {:DOWN, ^ref, :process, ^pid, {:domain_rejection, "one"}}, 5000
    assert File.exists?(Path.join([dir, "attempts", "one.rejected"]))
    {:ok, second, ref2} = Campaign.start_monitored(dir: dir, manifest: manifest, scheduler: scheduler, core: "unused")
    assert_receive {:DOWN, ^ref2, :process, ^second, {:attempts_exhausted, "one"}}, 5000
    assert Jason.decode!(File.read!(Path.join([dir, "attempts", "one.json"]))) == %{"count" => 1}
  end
end




