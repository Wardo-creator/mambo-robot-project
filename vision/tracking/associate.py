from prepare import *
import torch,itertools

def describe(frame,mask):
    lab=cv2.cvtColor(frame,cv2.COLOR_BGR2LAB)
    pix=lab[mask>0].astype(float)/255
    return np.r_[pix.mean(0),np.percentile(pix,[25,75],axis=0).flatten()]

def train():
    rows=[]
    for line in (R/"train.txt").read_text().splitlines():
        f=R/line
        if not f.stem.startswith('v'): continue
        im=cv2.resize(cv2.imread(str(f)),(320,180))
        for lab in (R/"labels/train"/f.with_suffix(".txt").name).read_text().splitlines():
            p=np.array(lab.split()[1:],float).reshape(-1,2)
            # Only on fixed training views: seated background person below 70% height.
            y=p[:,1].min()
            if .62<y<.70: continue
            mask=cv2.fillPoly(np.zeros((180,320),np.uint8),[(p*[319,179]).astype('int32')],1)
            rows.append((f.stem[:2],y<.62,describe(im,mask)))
    pairs=[(np.abs(a[2]-b[2]),int(a[1]==b[1])) for a,b in itertools.combinations(rows,2) if a[0]==b[0]]
    x=torch.tensor(np.stack([p[0] for p in pairs]),dtype=torch.float32)
    y=torch.tensor([p[1] for p in pairs],dtype=torch.float32)
    torch.manual_seed(42)
    # Nonnegative distance penalties, regularized binary logistic regression.
    w=torch.zeros(9,requires_grad=True)
    bias=torch.tensor(0.,requires_grad=True)
    opt=torch.optim.Adam([w,bias],lr=.05)
    for _ in range(500):
        score=bias-x.matmul(w)
        loss=torch.nn.functional.binary_cross_entropy_with_logits(score,y,pos_weight=(1-y).sum()/y.sum())+.0002*w.square().mean()
        opt.zero_grad();loss.backward();opt.step()
        with torch.no_grad(): w.clamp_(min=0)
    print(len(rows),len(y),y.sum().item(),bias.item(),w.tolist())
    np.savez(R/"association.npz",w=w.detach().numpy(),bias=bias.item())

if __name__=="__main__":
    torch.set_num_threads(1)
    train()
