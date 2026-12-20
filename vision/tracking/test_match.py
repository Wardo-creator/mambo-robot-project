from track import Matcher
import numpy as np

a=(np.zeros(9),np.array([1.,0.]))
b=(np.ones(9),np.array([0.,1.]))
m=Matcher()
m.step({1:a,2:b},1)
for _ in range(15): m.step({1:a,2:b})
for _ in range(30): assert m.step({2:b})[0] in ("lost","search")
for _ in range(15): assert m.step({3:a,4:a})[0]=="search"
for _ in range(5): assert m.step({3:a,2:b})[0]=="search"
assert m.step({3:a,2:b})[0]=="rebind"
assert m.tid==3
m.step({})
for _ in range(9): assert m.step({2:a,4:b})[0]=="search"
assert m.step({2:a,4:b})[0]=="rebind"
assert m.tid==2
print("PASS")
