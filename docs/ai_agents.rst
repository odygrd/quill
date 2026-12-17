.. title:: Using Quill with AI Agents

.. meta::
   :description: Install the Quill agent skill so that AI coding agents write current Quill code and migrate projects from spdlog and other logging libraries, or point them at llms.txt.

Using Quill with AI Agents
==========================

Coding agents often write the API of an old Quill release, such as ``quill::start()``. The Quill skill gives them the
current API, and the mappings to migrate a project from spdlog, glog, fmtlog, Boost.Log, NanoLog, ``printf`` or
``std::cout``.

Install the Skill
-----------------

In Claude Code 2.1.142 or later, add this repository as a plugin marketplace and install the ``quill`` plugin:

.. code-block:: text

   /plugin marketplace add odygrd/quill
   /plugin install quill@odygrd-quill

From 2.1.275, ``/plugin install quill --marketplace odygrd/quill`` does both. In a shell, write ``claude plugin`` in
place of ``/plugin``; there the one-step form needs 2.1.292. The plugin follows ``master``.

For any other agent that reads `Agent Skills <https://agentskills.io>`__, copy the
`skills/quill <https://github.com/odygrd/quill/tree/master/skills/quill>`__ folder into its skills directory:
``.agents/skills/`` for Codex, Cursor and Gemini CLI, ``.claude/skills/`` for Claude Code, in the project or in your
home directory.

Use the skill from the same Quill tag as your project's dependency. For the latest released tag, see the
`stable guide <https://quillcpp.readthedocs.io/en/stable/ai_agents.html>`__.

.. parsed-literal::

   git clone --depth 1 --branch |release| https://github.com/odygrd/quill.git
   mkdir -p ~/.agents/skills; cp -r quill/skills/quill ~/.agents/skills/

If you vendor Quill, copy ``skills/quill`` from your vendored source tree.

llms.txt
--------

For agents without skills, this documentation is published in the `llms.txt <https://llmstxt.org>`__ format:

- `llms.txt <https://quillcpp.readthedocs.io/llms.txt>`__ lists every page with a one-line description.
- `llms-full.txt <https://quillcpp.readthedocs.io/llms-full.txt>`__ holds the guides and the API reference in one
  Markdown file.
- Every page is also available as Markdown, linked from ``llms.txt``.
