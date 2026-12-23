"""Redate à la version en tête du changelog les assets apparus depuis un commit de version : python3 redater.py <arbre> <commit>"""
import json, subprocess, sys
wt, base = sys.argv[1:3]
P = 'data/assets/asset_versions.json'
old = json.loads(subprocess.run(['git', '-C', wt, 'show', f'{base}:{P}'], capture_output=True, text=True, check=True).stdout)
new = json.load(open(f'{wt}/{P}', encoding='utf-8'))
def cut(o, n):
    return {k: (cut(o[k], v) if isinstance(v, dict) and isinstance(o.get(k), dict) else v) for k, v in n.items() if k in o}
gone = {k for k in new if k not in old}
json.dump(cut(old, new), open(f'{wt}/{P}', 'w', encoding='utf-8'), ensure_ascii=False, indent=2)
print('clés de tête retirées', len(gone))
subprocess.run([sys.executable, 'tools/assets/asset_versions.py'], cwd=wt, check=True)
