"""daw_console por entrada e saída padrão, com timeout por comando (encerra só o processo que abriu)."""
import queue
import subprocess
import sys
import threading


class Console:
    def __init__(self, exe, env=None, args=()):
        self.process = subprocess.Popen([exe, *args], stdin=subprocess.PIPE, stdout=subprocess.PIPE, encoding="utf-8",
                                        errors="replace", env=env)
        self.lines = queue.Queue()
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in self.process.stdout:
            self.lines.put(line.rstrip("\r\n"))
        self.lines.put(None)

    def run(self, command, must=True, status=False, timeout=60):
        self.process.stdin.write(command + "\n")
        self.process.stdin.flush()
        output = []
        while True:
            try:
                line = self.lines.get(timeout=timeout)
            except queue.Empty:
                self.process.kill()
                sys.exit("sem resposta do console: " + command)
            if line is None:
                sys.exit("console fechou em: " + command)
            if line == "ok" or line.startswith("erro:"):
                if must and line != "ok":
                    self.process.kill()
                    sys.exit(f"{command}: {line}")
                return (output, line) if status else output
            output.append(line)

    def close(self, timeout=60):
        try:
            self.process.stdin.write("quit!\n")
            self.process.stdin.close()
            self.process.wait(timeout=timeout)
            return True
        except (OSError, subprocess.TimeoutExpired):
            self.process.kill()
            self.process.wait()
            return False
