(function () {
  var source = document.getElementById('source');
  var pagesEl = document.getElementById('pages');
  var pageInfo = document.getElementById('pageInfo');
  var docTitle = document.querySelector('.toolbar .doc-title').textContent;

  var probe = document.createElement('div');
  probe.className = 'page';
  probe.style.cssText = 'position:absolute;left:-9999px;top:0;visibility:hidden';
  document.body.appendChild(probe);
  var gapProbe = document.createElement('div');
  gapProbe.style.cssText = 'position:absolute;left:-9999px;top:0;visibility:hidden;width:var(--page-gap)';
  document.body.appendChild(gapProbe);

  var pageW, pageH, pageGap, contentW, contentH;
  function measure() {
    var cs = getComputedStyle(probe);
    pageW = probe.offsetWidth;
    pageH = probe.offsetHeight;
    pageGap = gapProbe.offsetWidth;
    contentW = pageW - parseFloat(cs.paddingLeft) - parseFloat(cs.paddingRight);
    contentH = pageH - parseFloat(cs.paddingTop) - parseFloat(cs.paddingBottom);
  }

  var curPage = null, curClip = null, pageHasContent = false;
  var pagesList = [], stackEls = [], stackProtos = [];

  function startPage() {
    var p = document.createElement('div');
    p.className = 'page';
    var header = document.createElement('div');
    header.className = 'page-header';
    var clip = document.createElement('div');
    clip.className = 'page-clip md-content';
    clip.style.width = contentW + 'px';
    clip.style.height = contentH + 'px';
    var footer = document.createElement('div');
    footer.className = 'page-footer';
    p.appendChild(header);
    p.appendChild(clip);
    p.appendChild(footer);
    pagesEl.appendChild(p);
    curPage = { page: p, header: header, footer: footer };
    curClip = clip;
    pageHasContent = false;
    stackEls = [];
    stackProtos = [];
    pagesList.push(curPage);
  }

  function fits() {
    return curClip.scrollHeight <= curClip.clientHeight + 1;
  }
  function container() {
    return stackEls.length ? stackEls[stackEls.length - 1] : curClip;
  }
  function ensureStack(stack) {
    while (stackProtos.length > stack.length) {
      stackProtos.pop();
      stackEls.pop();
    }
    while (stackProtos.length < stack.length) {
      var proto = stack[stackProtos.length];
      var el = proto.cloneNode(false);
      container().appendChild(el);
      stackEls.push(el);
      stackProtos.push(proto);
    }
  }
  function isBlankText(n) {
    return n.nodeType === 3 && !n.nodeValue.trim();
  }

  function makePreShell(node) {
    var root = node.cloneNode(false);
    var target = root;
    if (node.firstElementChild) {
      target = node.firstElementChild.cloneNode(false);
      root.appendChild(target);
    }
    return { root: root, target: target };
  }
  function splitPre(node, stack) {
    var lines = node.textContent.split('\n');
    if (lines.length > 1 && lines[lines.length - 1] === '') lines.pop();
    ensureStack(stack);
    var shell = makePreShell(node);
    container().appendChild(shell.root);
    for (var i = 0; i < lines.length;) {
      var text = lines[i] + (i < lines.length - 1 ? '\n' : '');
      var tn = document.createTextNode(text);
      shell.target.appendChild(tn);
      if (fits()) {
        pageHasContent = true;
        i++;
        continue;
      }
      shell.target.removeChild(tn);
      if (!pageHasContent) {
        shell.target.appendChild(tn);
        pageHasContent = true;
        i++;
      } else if (!shell.target.childNodes.length) {
        shell.root.parentNode.removeChild(shell.root);
      }
      if (i < lines.length) {
        startPage();
        ensureStack(stack);
        shell = makePreShell(node);
        container().appendChild(shell.root);
      }
    }
  }

  function textPointAt(root, count) {
    var walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
    var node, seen = 0;
    while ((node = walker.nextNode())) {
      var len = node.nodeValue.length;
      if (seen + len >= count) return { node: node, offset: count - seen };
      seen += len;
    }
    return { node: root, offset: root.childNodes.length };
  }
  function prefixShell(node, count) {
    var shell = node.cloneNode(false);
    if (count <= 0) return shell;
    var end = textPointAt(node, count);
    var range = document.createRange();
    range.setStart(node, 0);
    range.setEnd(end.node, end.offset);
    shell.appendChild(range.cloneContents());
    return shell;
  }
  function splitInline(node, stack) {
    var remaining = node.cloneNode(true);
    while (true) {
      var whole = remaining.cloneNode(true);
      container().appendChild(whole);
      if (fits()) {
        pageHasContent = true;
        return;
      }
      container().removeChild(whole);
      var total = remaining.textContent.length;
      if (total === 0) {
        if (pageHasContent) {
          startPage();
          ensureStack(stack);
          continue;
        }
        container().appendChild(remaining);
        pageHasContent = true;
        return;
      }
      var lo = 1, hi = total - 1, best = 0;
      while (lo <= hi) {
        var mid = (lo + hi) >> 1;
        var test = prefixShell(remaining, mid);
        container().appendChild(test);
        var ok = fits();
        container().removeChild(test);
        if (ok) { best = mid; lo = mid + 1; }
        else hi = mid - 1;
      }
      var flat = remaining.textContent;
      if (best > 0 && best < flat.length &&
          /[A-Za-z0-9_]/.test(flat.charAt(best - 1)) &&
          /[A-Za-z0-9_]/.test(flat.charAt(best))) {
        var ws = best - 1;
        while (ws > 0 && !/\s/.test(flat.charAt(ws))) ws--;
        if (ws > 0) best = ws;
      }
      if (best <= 0) {
        if (pageHasContent) {
          startPage();
          ensureStack(stack);
          continue;
        }
        container().appendChild(remaining);
        pageHasContent = true;
        return;
      }
      var end = textPointAt(remaining, best);
      var range = document.createRange();
      range.setStart(remaining, 0);
      range.setEnd(end.node, end.offset);
      var part = remaining.cloneNode(false);
      part.appendChild(range.extractContents());
      container().appendChild(part);
      pageHasContent = true;
      if (!remaining.textContent.length) return;
      startPage();
      ensureStack(stack);
    }
  }

  function splitContainer(node, stack, stackShell) {
    var proto = stackShell || node.cloneNode(false);
    var childStack = stack.concat([proto]);
    ensureStack(childStack);
    var kids = [];
    for (var i = 0; i < node.childNodes.length; i++) {
      if (!isBlankText(node.childNodes[i])) kids.push(node.childNodes[i]);
    }
    if (!kids.length) {
      container().appendChild(node.cloneNode(true));
      pageHasContent = true;
      return;
    }
    for (var j = 0; j < kids.length; j++) {
      ensureStack(childStack);
      placeBlock(kids[j], childStack);
    }
  }

  function splitList(node, stack) {
    var proto = node.cloneNode(false);
    var isOl = node.tagName === 'OL';
    var base = isOl ? (parseInt(node.getAttribute('start') || '1', 10) || 1) : 1;
    var childStack = stack.concat([proto]);
    ensureStack(childStack);
    var items = [];
    for (var i = 0; i < node.childNodes.length; i++) {
      if (node.childNodes[i].nodeType === 1) items.push(node.childNodes[i]);
    }
    for (var j = 0; j < items.length; j++) {
      if (isOl) proto.setAttribute('start', String(base + j));
      ensureStack(childStack);
      placeBlock(items[j], childStack);
    }
  }

  function makeTableShell(node) {
    var table = node.cloneNode(false);
    var thead = node.querySelector('thead');
    if (thead) table.appendChild(thead.cloneNode(true));
    var tbody = document.createElement('tbody');
    table.appendChild(tbody);
    return { root: table, target: tbody };
  }
  function splitTable(node, stack) {
    var tbodySrc = node.querySelector('tbody');
    var rows = [];
    if (tbodySrc) {
      for (var i = 0; i < tbodySrc.children.length; i++) rows.push(tbodySrc.children[i]);
    } else {
      for (var j = 0; j < node.children.length; j++) {
        if (node.children[j].tagName === 'TR') rows.push(node.children[j]);
      }
    }
    if (!rows.length) {
      container().appendChild(node.cloneNode(true));
      pageHasContent = true;
      return;
    }
    ensureStack(stack);
    var shell = makeTableShell(node);
    container().appendChild(shell.root);
    for (var k = 0; k < rows.length;) {
      var row = rows[k].cloneNode(true);
      shell.target.appendChild(row);
      if (fits()) {
        pageHasContent = true;
        k++;
        continue;
      }
      shell.target.removeChild(row);
      if (!pageHasContent) {
        shell.target.appendChild(row);
        pageHasContent = true;
        k++;
      } else if (!shell.target.children.length) {
        shell.root.parentNode.removeChild(shell.root);
      }
      if (k < rows.length) {
        startPage();
        ensureStack(stack);
        shell = makeTableShell(node);
        container().appendChild(shell.root);
      }
    }
  }

  function placeBlock(node, stack) {
    if (node.nodeType === 3) {
      if (!node.nodeValue.trim()) return;
      var p = document.createElement('p');
      p.textContent = node.nodeValue;
      node = p;
    }
    if (node.nodeType !== 1) return;
    var tag = node.tagName;
    var clone = node.cloneNode(true);
    container().appendChild(clone);
    if (fits()) {
      pageHasContent = true;
      return;
    }
    container().removeChild(clone);
    if (tag === 'PRE') splitPre(node, stack);
    else if (tag === 'UL' || tag === 'OL') splitList(node, stack);
    else if (tag === 'TABLE') splitTable(node, stack);
    else if (tag === 'BLOCKQUOTE' || tag === 'DIV' || tag === 'SECTION')
      splitContainer(node, stack);
    else if (tag.charAt(0) === 'H' && pageHasContent) {
      startPage();
      ensureStack(stack);
      placeBlock(node, stack);
    } else splitInline(node, stack);
  }

  function layout() {
    measure();
    pagesEl.innerHTML = '';
    pagesList = [];
    startPage();
    for (var i = 0; i < source.childNodes.length; i++) {
      var node = source.childNodes[i];
      if (isBlankText(node)) continue;
      ensureStack([]);
      placeBlock(node, []);
    }
    var total = pagesList.length;
    for (var p = 0; p < total; p++) {
      var item = pagesList[p];
      var meta = {
        'data-page': String(p + 1),
        'data-total': String(total),
        'data-title': docTitle
      };
      var targets = [item.page, item.header, item.footer];
      for (var t = 0; t < targets.length; t++) {
        for (var key in meta) targets[t].setAttribute(key, meta[key]);
      }
      var num = document.createElement('span');
      num.className = 'page-number';
      num.textContent = (p + 1) + ' / ' + total;
      item.footer.appendChild(num);
    }
    pageInfo.textContent = total + (total === 1 ? ' page' : ' pages') + ' (A4)';
  }

  layout();
  window.addEventListener('load', layout);

  async function refresh() {
    try {
      var res = await fetch('/content', { cache: 'no-store' });
      if (res.ok) {
        source.innerHTML = await res.text();
        layout();
      }
    } catch (e) {
      location.reload();
    }
  }
  var es = new EventSource('/events');
  es.onmessage = function () { refresh(); };
})();
