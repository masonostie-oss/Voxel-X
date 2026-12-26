# cuts the power (SIGKILL) at random moments while this version opens and saves a 1.0 world, then checks it opens as before
import os, random, shutil, signal, subprocess, sys, time
T = sys.argv[1]; D = T + '/v1.0'; CUR = T + '/cur/dump'
random.seed(7)
t0 = time.time(); subprocess.run([CUR, D + '/conv', D + '/x.txt', 'save'], check=True); span = time.time() - t0
same = bad = 0
for i in range(200):
    w = T + '/cut'; shutil.rmtree(w, ignore_errors=True); shutil.copytree(D + '/world', w)
    p = subprocess.Popen([CUR, w, T + '/cut.txt', 'save'])
    time.sleep(random.random() * span)
    p.send_signal(signal.SIGKILL); p.wait()
    r = subprocess.run([CUR, w, T + '/after.txt'], capture_output=True)
    if r.returncode == 0 and open(T + '/after.txt').read() == open(D + '/old.txt').read(): same += 1
    else: bad += 1; print('cut', i, 'returned', r.returncode, r.stderr[:200])
print('save takes %.2f s; %d cuts: opened as before %d, not %d' % (span, same + bad, same, bad))
