from flask import Flask, request, jsonify
import requests
from bs4 import BeautifulSoup

app = Flask(__name__)
UA = "PS2-Search-Bridge/0.1 (homebrew prototype)"

@app.get("/health")
def health():
    return jsonify({"ok": True, "service": "PS2 Search Bridge", "version": "0.1"})

@app.get("/search")
def search():
    q = (request.args.get("q") or "").strip()
    if not q:
        return jsonify({"error": "Informe o parâmetro q"}), 400
    try:
        r = requests.get(
            "https://html.duckduckgo.com/html/",
            params={"q": q},
            headers={"User-Agent": UA},
            timeout=15,
        )
        r.raise_for_status()
        soup = BeautifulSoup(r.text, "html.parser")
        results = []
        for item in soup.select(".result"):
            a = item.select_one(".result__a")
            snippet = item.select_one(".result__snippet")
            if not a:
                continue
            results.append({
                "title": a.get_text(" ", strip=True),
                "url": a.get("href", ""),
                "snippet": snippet.get_text(" ", strip=True) if snippet else ""
            })
            if len(results) >= 10:
                break
        return jsonify({"query": q, "results": results})
    except requests.RequestException as exc:
        return jsonify({"error": "Falha ao consultar a web", "detail": str(exc)}), 502

if __name__ == "__main__":
    app.run(host="0.0.0.0", port=8080)
