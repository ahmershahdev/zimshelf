// SPDX-License-Identifier: GPL-3.0-or-later
globalThis.zimShelf = (() => {
    function articleText() {
        const nodes = [];
        const pieces = [];
        const walker = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT, {
            acceptNode: node => node.length && !node.parentElement.closest("script, style, noscript")
                ? NodeFilter.FILTER_ACCEPT : NodeFilter.FILTER_REJECT
        });
        let length = 0;
        for (let node = walker.nextNode(); node; node = walker.nextNode()) {
            nodes.push({ node, start: length });
            pieces.push(node.data);
            length += node.length;
        }
        return { nodes, text: pieces.join("") };
    }

    function selectionAnchor() {
        const selection = window.getSelection();
        if (!selection || selection.rangeCount !== 1 || selection.isCollapsed)
            return null;
        const range = selection.getRangeAt(0);
        const { nodes, text } = articleText();
        let start = -1;
        let end = -1;
        for (const { node, start: offset } of nodes) {
            if (!range.intersectsNode(node))
                continue;
            if (start < 0)
                start = offset + (node === range.startContainer ? range.startOffset : 0);
            end = offset + (node === range.endContainer ? range.endOffset : node.length);
        }
        if (start < 0 || end <= start || end - start > 4000)
            return null;
        const quote = text.slice(start, end);
        return quote.trim() ? { start, quote, prefix: text.slice(Math.max(0, start - 48), start),
            suffix: text.slice(end, end + 48) } : null;
    }

    function locate(text, mark) {
        const { quote, prefix, suffix, start } = mark;
        if (text.slice(start, start + quote.length) === quote
                && text.slice(Math.max(0, start - prefix.length), start) === prefix
                && text.slice(start + quote.length, start + quote.length + suffix.length) === suffix)
            return start;
        const context = prefix + quote + suffix;
        const match = text.indexOf(context);
        if (match >= 0 && text.indexOf(context, match + 1) < 0)
            return match + prefix.length;
        const only = text.indexOf(quote);
        return only >= 0 && text.indexOf(quote, only + 1) < 0 ? only : -1;
    }

    function boundary(nodes, offset) {
        let low = 0;
        let high = nodes.length - 1;
        while (low < high) {
            const middle = Math.floor((low + high + 1) / 2);
            if (nodes[middle].start <= offset)
                low = middle;
            else
                high = middle - 1;
        }
        return [nodes[low].node, offset - nodes[low].start];
    }

    function showHighlights(marks, focusedId) {
        if (!CSS.highlights || !document.body)
            return false;
        CSS.highlights.delete("zimshelf-saved");
        CSS.highlights.delete("zimshelf-focused");
        if (!marks.length)
            return false;
        const { nodes, text } = articleText();
        const saved = new Highlight();
        let focused;
        for (const mark of marks) {
            const start = locate(text, mark);
            if (start < 0)
                continue;
            const range = new Range();
            range.setStart(...boundary(nodes, start));
            range.setEnd(...boundary(nodes, start + mark.quote.length));
            saved.add(range);
            if (mark.id === focusedId)
                focused = range;
        }
        CSS.highlights.set("zimshelf-saved", saved);
        if (focused) {
            const emphasis = new Highlight(focused);
            emphasis.priority = 1;
            CSS.highlights.set("zimshelf-focused", emphasis);
            const rect = focused.getBoundingClientRect();
            window.scrollBy(0, rect.top - Math.min(window.innerHeight / 3, 160));
        }
        return Boolean(focused);
    }

    return { selectionAnchor, showHighlights };
})();
