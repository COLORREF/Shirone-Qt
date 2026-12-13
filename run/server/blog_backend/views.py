"""
API 视图
"""
from pathlib import Path
from django.http import HttpResponse, Http404
from django.conf import settings
from django.views.static import serve

WASM_ROOT = Path(__file__).resolve().parent.parent / "www"


def index_page(request):
    """博客首页"""
    index_path = settings.SHIRONE_WWW_ROOT / "index.html"
    if not index_path.is_file():
        raise Http404("index.html not found")
    return HttpResponse(
        index_path.read_bytes(),
        content_type="text/html; charset=utf-8",
    )


def static_file(request, path):
    return serve(request, path, document_root=settings.SHIRONE_WWW_ROOT)


def well_known(request, path=None):
    """屏蔽浏览器探针请求（.well-known/*）"""
    return HttpResponse(status=204)
