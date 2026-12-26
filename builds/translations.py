#!/usr/bin/env python3
"""The translations of the Editor (translations/editor_<language>.ts).

  builds/translations.py check [LANGUAGE...]
      Lists, for each language, the texts of the sources that have no
      translation, and counts the entries no text uses any more. Fails
      when a text is missing.
  builds/translations.py add FILE.json
      Adds or replaces translations:
      {"fr": {"WindowContext": {"English text": "Texte français"}}, "ja": ...}
      A text with %n has a list, one form per plural of the language.
  builds/translations.py prune [LANGUAGE...]
      Removes the entries no text uses any more.

The files are kept by hand: lupdate is only run on a temporary file, to
find the texts of the sources (it would rewrite the files of the
repository, and drops the backslash of "\\e[]" in a QML text).
Without LANGUAGE: the complete ones (fr, ja, zh_CN); `check de` or
`check all` for the others. See docs/Translation.adoc.
"""
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ElementTree

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COMPLETE = ["fr", "ja", "zh_CN"]


def ts_path(language):
    return os.path.join(ROOT, "translations", "editor_%s.ts" % language)


def languages(arguments):
    if "all" in arguments:
        found = sorted(name[len("editor_"):-len(".ts")] for name in os.listdir(os.path.join(ROOT, "translations"))
                       if name.startswith("editor_") and name.endswith(".ts"))
        return found
    return arguments or COMPLETE


def lupdate():
    candidates = [os.environ.get("LUPDATE", "")]
    if os.environ.get("QT_DIR"):
        candidates.append(os.path.join(os.environ["QT_DIR"], "bin", "lupdate"))
    candidates += [shutil.which("lupdate") or "", shutil.which("lupdate-qt6") or "",
                   "/opt/homebrew/bin/lupdate", "/usr/lib/qt6/bin/lupdate"]
    for one in candidates:
        if one and os.path.exists(one):
            return one
    sys.exit("lupdate was not found: install Qt's tools (qttools), or set QT_DIR or LUPDATE")


def source_texts():
    """Every (context, text) of the sources, with whether it has plurals"""
    with tempfile.TemporaryDirectory() as folder:
        found = os.path.join(folder, "sources.ts")
        result = subprocess.run([lupdate(), os.path.join(ROOT, "src"), "-ts", found, "-no-obsolete", "-locations", "none"],
                                capture_output=True, text=True)
        if result.returncode != 0 or not os.path.exists(found):
            sys.exit("lupdate failed:\n" + result.stdout + result.stderr)
        texts = {}
        for context in ElementTree.parse(found).getroot().findall("context"):
            for message in context.findall("message"):
                texts[(context.findtext("name"), message.findtext("source"))] = message.get("numerus") == "yes"
        return texts


def entries(language):
    """Every (context, text) of a file, with its translation (a list for plurals)"""
    found = {}
    for context in ElementTree.parse(ts_path(language)).getroot().findall("context"):
        for message in context.findall("message"):
            translation = message.find("translation")
            forms = [form.text or "" for form in translation.findall("numerusform")] if translation is not None else []
            text = forms if forms else ((translation.text or "") if translation is not None else "")
            unfinished = translation is None or translation.get("type") == "unfinished" or not (text if forms == [] else all(forms))
            found[(context.findtext("name"), message.findtext("source"))] = None if unfinished else text
    return found


def without_backslashes(key):
    return (key[0], key[1].replace("\\", ""))


def compare(language, texts):
    """The texts without a translation, and the entries without a text"""
    have = entries(language)
    # a text of a QML file whose backslash lupdate dropped
    loose = {without_backslashes(key) for key, value in have.items() if value is not None}
    missing = sorted(key for key in texts if have.get(key) is None and key not in loose)
    wanted = set(texts) | {key for key in have if without_backslashes(key) in texts}
    unused = sorted(key for key in have if key not in wanted)
    return missing, unused


def check(arguments):
    texts = source_texts()
    failed = False
    for language in languages(arguments):
        missing, unused = compare(language, texts)
        print("%s: %d texts, %d without a translation, %d entries not used any more"
              % (language, len(texts), len(missing), len(unused)))
        for context, text in missing:
            print("  %s | %s" % (context, json.dumps(text, ensure_ascii=False)))
        failed = failed or bool(missing)
    return 1 if failed else 0


def escape(text):
    return (text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
            .replace("'", "&apos;").replace('"', "&quot;"))


def message_xml(source, translation):
    if isinstance(translation, list):
        forms = "".join("            <numerusform>%s</numerusform>\n" % escape(form) for form in translation)
        return ('    <message numerus="yes">\n        <source>%s</source>\n        <translation>\n%s        </translation>\n'
                "    </message>\n" % (escape(source), forms))
    return ("    <message>\n        <source>%s</source>\n        <translation>%s</translation>\n    </message>\n"
            % (escape(source), escape(translation)))


MESSAGE = r'    <message(?: numerus="yes")?>\n(?:(?!    </message>\n).*\n)*?        <source>%s</source>\n(?:(?!    </message>\n).*\n)*?    </message>\n'


def set_entry(content, context, source, translation):
    block = re.search(r"<context>\n    <name>%s</name>\n.*?</context>\n" % re.escape(escape(context)), content, re.S)
    new = message_xml(source, translation)
    if not block:
        return content.replace("</TS>", "<context>\n    <name>%s</name>\n%s</context>\n</TS>" % (escape(context), new))
    body = block.group(0)
    old = re.search(MESSAGE % re.escape(escape(source)), body)
    if old:
        body = body[:old.start()] + new + body[old.end():]
    else:
        body = body[:-len("</context>\n")] + new + "</context>\n"
    return content[:block.start()] + body + content[block.end():]


def remove_entry(content, context, source):
    block = re.search(r"<context>\n    <name>%s</name>\n.*?</context>\n" % re.escape(escape(context)), content, re.S)
    if not block:
        return content
    body = re.sub(MESSAGE % re.escape(escape(source)), "", block.group(0), count=1)
    if "<message" not in body:
        body = ""
    return content[:block.start()] + body + content[block.end():]


def write(language, content):
    ElementTree.fromstring(content.encode("utf-8"))  # still a valid file
    with open(ts_path(language), "w", encoding="utf-8", newline="\n") as file:
        file.write(content)


def add(arguments):
    if len(arguments) != 1:
        sys.exit(__doc__)
    with open(arguments[0], encoding="utf-8") as file:
        wanted = json.load(file)
    texts = source_texts()
    known = set(texts) | {without_backslashes(key) for key in texts}
    for language, contexts in wanted.items():
        with open(ts_path(language), encoding="utf-8") as file:
            content = file.read()
        count = 0
        for context, pairs in contexts.items():
            for source, translation in pairs.items():
                key = (context, source)
                if key not in known and without_backslashes(key) not in known:
                    print("%s: no text %s in %s (added anyway)" % (language, json.dumps(source, ensure_ascii=False), context))
                if texts.get(key) and not isinstance(translation, list):
                    sys.exit("%s | %s has plurals (%%n): give a list of forms" % (context, source))
                content = set_entry(content, context, source, translation)
                count += 1
        write(language, content)
        print("%s: %d translations written" % (language, count))
    return 0


def prune(arguments):
    texts = source_texts()
    for language in languages(arguments):
        unused = compare(language, texts)[1]
        with open(ts_path(language), encoding="utf-8") as file:
            content = file.read()
        for context, source in unused:
            content = remove_entry(content, context, source)
        write(language, content)
        print("%s: %d entries removed" % (language, len(unused)))
    return 0


if __name__ == "__main__":
    if hasattr(signal, "SIGPIPE"):
        signal.signal(signal.SIGPIPE, signal.SIG_DFL)  # `check | head`
    commands = {"check": check, "add": add, "prune": prune}
    if len(sys.argv) < 2 or sys.argv[1] not in commands:
        sys.exit(__doc__)
    sys.exit(commands[sys.argv[1]](sys.argv[2:]))
