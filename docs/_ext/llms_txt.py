"""Write llms.txt, llms-full.txt and the Markdown of each page into the HTML output.

The files are rendered from the doctrees that Sphinx resolves for the HTML pages, so included
snippets, tabs and the Doxygen API reference are in them and they cannot drift from the docs.

- llms.txt: the index in the llmstxt.org format. Each entry of the root toctree is a section that
  lists its pages, with the ``:description:`` of each page's ``.. meta::`` or its first sentence.
- llms-full.txt: the pages of those sections as one Markdown file, in the same order.
- <page>.html.md next to each <page>.html, which llms.txt and the links between pages point to; a
  link to an anchor points to the HTML, as the Markdown has no anchors. The Markdown that Read the
  Docs derives from the HTML puts a code listing with line numbers on one line. Of embedded HTML
  only the links are kept; an image becomes a link to its file.

Options in conf.py: ``llms_txt_notes``, Markdown placed below the summary of llms.txt, and
``llms_txt_optional``, root toctree entries whose pages go under "Optional" in llms.txt and stay
out of llms-full.txt. Read the Docs serves both files of the default version at the site root.
"""

import html
import re
from pathlib import Path
from urllib.parse import urljoin

from docutils import nodes
from sphinx import addnodes

SKIPPED = (nodes.comment, nodes.target, nodes.meta, nodes.substitution_definition, nodes.colspec,
           addnodes.index, addnodes.toctree, addnodes.tabular_col_spec)


def collapse(text):
    return " ".join(text.split())


def code_span(text):
    text = collapse(text)
    ticks = "``" if "`" in text else "`"
    return f"{ticks} {text} {ticks}" if "`" in text else f"{ticks}{text}{ticks}"


def nest(blocks, first, rest):
    """Joins the blocks of a list item or quote; `first` prefixes the first line, `rest` the others."""
    lines = "\n\n".join(blocks).split("\n")
    return "\n".join(((rest if index else first) + line).rstrip() for index, line in enumerate(lines))


class Markdown:
    """Renders one resolved doctree as Markdown. Links become absolute URLs, those to other pages
    without an anchor URLs of their Markdown (`markdown_urls`); `images` maps the path of each image
    to its URL."""

    def __init__(self, page_url, markdown_urls, images):
        self.page_url = page_url
        self.markdown_urls = markdown_urls
        self.images = images

    def link(self, uri):
        url = urljoin(self.page_url, uri)
        return url if "#" in url else self.markdown_urls.get(url, url)

    def inline(self, node):
        if isinstance(node, nodes.Text):
            return node.astext().replace("\n", " ")
        if isinstance(node, nodes.image):
            return f"![{node.get('alt', '')}]({urljoin(self.page_url, self.images.get(node['uri'], node['uri']))})"
        if isinstance(node, nodes.raw):
            # Of embedded HTML only its links are kept
            links = re.findall(r'<a\s[^>]*?href="([^"]*)"[^>]*>(.*?)</a>', node.astext(), re.S)
            return " ".join(f"[{collapse(html.unescape(re.sub(r'<[^>]*>', '', label)))}]({self.link(html.unescape(href))})"
                            for href, label in links if "html" in node.get("format", "").split())
        if isinstance(node, SKIPPED) or node.tagname == "si_icon":
            return ""
        if isinstance(node, nodes.literal):
            return code_span(node.astext())
        text = "".join(self.inline(child) for child in node.children)
        if isinstance(node, nodes.strong) and text.strip():
            return f"**{text.strip()}**"
        if isinstance(node, nodes.emphasis) and text.strip():
            return f"*{text.strip()}*"
        if isinstance(node, nodes.reference) and text.strip():
            # A link to a place on the same page points to that place in the HTML page
            uri = node.get("refuri") or (f"#{node['refid']}" if node.get("refid") else "")
            return f"[{text.strip()}]({self.link(uri)})" if uri else text
        return text

    def children(self, node, level):
        """The blocks of the children of `node`; a run of inline children is one paragraph."""
        result, run = [], ""
        for child in list(node.children) + [None]:
            if isinstance(child, (nodes.Inline, nodes.Text)):
                run += self.inline(child)
                continue
            if run.strip():
                result.append(run.strip())
            run = ""
            if child is not None:
                result.extend(self.blocks(child, level))
        return result

    def blocks(self, node, level):
        """The Markdown blocks of `node`; `level` is the heading level of the enclosing section."""
        if isinstance(node, (nodes.raw, nodes.image)):
            text = self.inline(node)
            return [text] if text else []
        if isinstance(node, SKIPPED):
            return []
        if isinstance(node, nodes.section):
            title = [f"{'#' * min(level + 1, 6)} {self.inline(node[0]).strip()}"]
            return title + [block for child in node.children[1:] for block in self.blocks(child, level + 1)]
        if isinstance(node, nodes.rubric):
            text = self.inline(node).strip()
            return [f"{'#' * int(node['heading-level'])} {text}" if "heading-level" in node else f"**{text}**"]
        if isinstance(node, nodes.literal_block):
            language = node.get("language", "")
            fence = "````" if "```" in node.astext() else "```"
            return [f"{fence}{'' if language in ('default', 'none', 'guess') else language}\n{node.astext().rstrip()}\n{fence}"]
        if isinstance(node, (nodes.bullet_list, nodes.enumerated_list)):
            ordered = isinstance(node, nodes.enumerated_list)
            items = [nest(self.children(item, level) or [""], f"{number}. " if ordered else "- ", "   " if ordered else "  ")
                     for number, item in enumerate(node.children, node.get("start", 1))]
            return ["\n".join(items)]
        if isinstance(node, nodes.definition_list):
            items = []
            for item in node.children:
                term = ", ".join(self.inline(child).strip() for child in item.children if isinstance(child, nodes.term))
                body = [block for child in item.children if isinstance(child, nodes.definition)
                        for block in self.children(child, level)]
                items.append(nest([f"**{term}**"] + body, "- ", "  "))
            return ["\n".join(items)]
        if isinstance(node, nodes.field_list):
            return ["\n".join(nest([f"**{self.inline(field[0]).strip()}:**"] + self.children(field[1], level), "- ", "  ")
                              for field in node.children)]
        if isinstance(node, nodes.table):
            rows = [[" ".join(self.children(cell, level)).replace("\n", " ").replace("|", "\\|") for cell in row.children]
                    for row in node.findall(nodes.row)]
            width = max(len(row) for row in rows)
            if not next(node.findall(nodes.thead), None):
                rows.insert(0, [""] * width)
            lines = ["| " + " | ".join(row + [""] * (width - len(row))) + " |" for row in rows]
            return ["\n".join(lines[:1] + ["|" + "---|" * width] + lines[1:])]
        if isinstance(node, addnodes.desc):
            return self.api_entry(node, level)
        if isinstance(node, (nodes.Admonition, addnodes.seealso)):
            title = next((child for child in node.children if isinstance(child, nodes.title)), None)
            label = self.inline(title).strip() if title else node.tagname.replace("seealso", "see also").capitalize()
            body = [block for child in node.children if child is not title for block in self.blocks(child, level)]
            return [nest([f"**{label}:**"] + body, "> ", "> ")]
        if isinstance(node, nodes.block_quote):
            return [nest(self.children(node, level), "> ", "> ")]
        if isinstance(node, nodes.transition):
            return ["---"]
        if isinstance(node, nodes.title):
            return [f"**{self.inline(node).strip()}**"]
        if "contents" in node["classes"] or "toctree-wrapper" in node["classes"]:
            return []
        if node.get("type") == "md-tab-item":
            # The label and the content of a tab; a tab with no content left is dropped with its label
            body = [block for child in node.children[1:] for block in self.blocks(child, level)]
            return self.blocks(node.children[0], level) + body if body else []
        # Paragraphs, also those in which Breathe puts lists and code blocks, containers and tabs
        return self.children(node, level)

    def api_entry(self, node, level):
        """A class, function or member of the API reference: its signatures, then its description."""
        signatures = [code_span(child.astext()) for child in node.children if isinstance(child, addnodes.desc_signature)]
        body = [block for child in node.children if isinstance(child, addnodes.desc_content)
                for block in self.children(child, level + 1)]
        if not signatures:
            return body
        parent = node.parent
        while parent is not None and not isinstance(parent, addnodes.desc_content):
            parent = parent.parent
        if parent is not None:
            return [nest(["<br>".join(signatures)] + body, "- ", "  ")]
        # A top-level entity gets a heading, so that the reference can be searched by name
        return [f"{'#' * min(level + 1, 6)} {signatures[0]}"] + signatures[1:] + body


def description(doctree):
    for meta in doctree.findall(nodes.meta):
        if meta.get("name") == "description":
            return collapse(meta["content"])
    paragraph = next(doctree.findall(nodes.paragraph), None)
    return re.split(r"(?<=[.!?])\s", collapse(paragraph.astext()), maxsplit=1)[0] if paragraph is not None else ""


def write_llms_files(app, exception):
    if exception is not None or app.builder.name not in ("html", "dirhtml"):
        return

    env, config = app.env, app.config
    base = config.html_baseurl.rstrip("/") + "/"
    urls = {docname: urljoin(base, app.builder.get_target_uri(docname)) for docname in env.found_docs}
    markdown_urls = {url: url + ("index.html.md" if url.endswith("/") else ".md") for url in urls.values()}
    images = {path: f"{base}{app.builder.imagedir}/{name}" for path, (_docnames, name) in env.images.items()}
    pages = {}

    def page(docname):
        if docname not in pages:
            doctree = env.get_and_resolve_doctree(docname, app.builder)
            body = "\n\n".join(Markdown(urls[docname], markdown_urls, images).children(doctree, 0))
            # A build of only some pages has not created the directories of the others
            target = Path(app.builder.get_outfilename(docname) + ".md")
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text(body + "\n", encoding="utf-8")
            pages[docname] = (collapse(env.titles[docname].astext()), urls[docname], description(doctree), body)
        return pages[docname]

    # Every page gets its Markdown, also one that no toctree lists
    for docname in sorted(env.found_docs):
        page(docname)

    listed = {config.root_doc}

    def subtree(docname):
        if docname in env.found_docs and docname not in listed:
            listed.add(docname)
            yield docname
            for child in env.toctree_includes.get(docname, []):
                yield from subtree(child)

    # One section per entry of the root toctree, "self" for the root page alone, then "Optional"
    sections, optional_docnames = [], []
    for toctree in env.get_doctree(config.root_doc).findall(addnodes.toctree):
        for title, docname in toctree["entries"]:
            docnames = [config.root_doc] if docname == "self" else list(subtree(docname))
            if docname in config.llms_txt_optional:
                optional_docnames += docnames
            elif docnames:
                sections.append((title or page(docnames[0])[0], docnames, False))
    if optional_docnames:
        sections.append(("Optional", optional_docnames, True))

    summary = page(config.root_doc)[2]
    index = [f"# {config.project}", f"> {summary}", config.llms_txt_notes.strip()]
    full = [f"# {config.project} {config.release} documentation", f"> {summary}",
            f"The pages listed in {base}llms.txt, without its Optional section, in one file."]
    for title, docnames, optional in sections:
        entries = []
        for docname in docnames:
            page_title, url, text, body = page(docname)
            entries.append(f"- [{page_title}]({markdown_urls[url]})" + (f": {text}" if text else ""))
            if not optional:
                full.append(f"---\n\nSource: {url}\n\n{body}")
        index.append(f"## {title}\n\n" + "\n".join(entries))

    Path(app.outdir, "llms.txt").write_text("\n\n".join(part for part in index if part) + "\n", encoding="utf-8")
    Path(app.outdir, "llms-full.txt").write_text("\n\n".join(full) + "\n", encoding="utf-8")


def setup(app):
    app.add_config_value("llms_txt_notes", "", "html")
    app.add_config_value("llms_txt_optional", [], "html")
    app.connect("build-finished", write_llms_files)
    return {"parallel_read_safe": True, "parallel_write_safe": True}
