[dir, manifest, scheduler, core | rest] = System.argv()
workers = case rest do [] -> 1; [n] -> String.to_integer(n) end
case Campaign.start_monitored(dir: dir, manifest: manifest, scheduler: scheduler, core: core, workers: workers) do
  {:ok, pid, ref} ->
    receive do
      {:DOWN, ^ref, :process, ^pid, :normal} -> :ok
      {:DOWN, ^ref, :process, ^pid, reason} -> IO.inspect(reason); System.halt(1)
    end
  {:error, reason} -> IO.inspect(reason); System.halt(1)
end


