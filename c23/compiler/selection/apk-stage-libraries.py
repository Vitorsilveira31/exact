
from pathlib import Path
import fnmatch, hashlib, io, json, os, re, subprocess, sys, zipfile, zlib
import xml.etree.ElementTree as ET

scratch = Path(sys.argv[1]) if sys.argv[1] else None
out = scratch.parent if scratch else None
rules = []
services = {}
origins = {}
manifests = []
refusals = []
pins = []
artifacts = []
natives = []
assets = []
classes = {}
kotlin, host = sys.argv[2:4]
notices = []

def refuse(source, problem, remedy):
    line = f'{source}: {problem}. {remedy}.'
    refusals.append(line if line.isprintable() else repr(line))

# A rule consists of an optional condition and a class specification. The builder
# replaces the classes of both with the names that they match in the library's scope.
modifier = r'(?:allow(?:optimization|obfuscation|shrinking|accessmodification|repackage)|includecode|includedescriptorclasses)'
keep = r'-keep(?:names|classmembers|classmembernames|classeswithmembers|classeswithmembernames)?'
pattern = r'[\w$.*?<>]+'
kind = rf'(?:!?@{pattern}\s+|!?(?:public|final|abstract|synthetic)\s+)*!?(?:class|interface|@interface|enum)\s+'
spec = rf'!?{pattern}(?:\s*,\s*!?{pattern})*(?:\s+(?:extends|implements)\s+(?:@{pattern}\s+)?{pattern})?\s*(?:\{{[\w$.*?<>@!,;()\[\]\s%]*\}})?'
class_rule = re.compile(rf'((?:{keep}|-if)(?:\s*,\s*{modifier})*\s+{kind})({spec})')

annotations = [f'Runtime{v}isible{on}Annotations' for v in ('V', 'Inv') for on in ('', 'Parameter', 'Type')]
# The two lists hold every attribute of a class file (JVMS 4.7) except SourceFile and
# LineNumberTable. R8 writes the same lines and file names without those when it renames nothing.
attributes = ['Signature', 'InnerClasses', 'EnclosingMethod', 'Exceptions', 'MethodParameters', 'AnnotationDefault', *annotations,
              'PermittedSubclasses', 'Record', 'NestHost', 'NestMembers', 'Deprecated', 'Synthetic', 'BootstrapMethods',
              'ConstantValue', 'Code', 'Module', 'ModulePackages', 'ModuleMainClass']
other_attributes = ['SourceDebugExtension', 'LocalVariableTable', 'LocalVariableTypeTable', 'StackMapTable']

def attribute(name):
    """The attributes that a name or a pattern selects, or None if a library cannot keep one of them."""
    if name in ('*Annotation*', *attributes):
        return name
    return None if fnmatch.filter(other_attributes, name) else ','.join(fnmatch.filter(attributes, name))

def consumer(source, data):
    try:
        lines = data.decode('utf-8-sig').splitlines()
    except UnicodeError:
        refuse(source, 'invalid consumer rules', 'Supply UTF-8 text')
        return [], []
    text = '\n'.join(line.partition('#')[0] for line in lines)
    result = []
    omitted = []
    condition = None
    # R8 accepts multiple options per line. Never pass an unparsed option or
    # an @file include to the compiler, including after a closing brace.
    for match in re.finditer(r'-(?:assume[a-z]+|identifiernamestring)\s[^{}-]*(?:\{[^{}]*\})?|-?(?:module-info|[^-])+|-', text):
        rule = match[0].strip()
        if not rule:
            continue
        number = text.count('\n', 0, match.start() + match[0].index(rule)) + 1
        line = f'{source}:{number}'
        valid = class_rule.fullmatch(rule)
        if valid and (not condition or rule.startswith('-keep')):
            if rule.startswith('-if'):
                condition = valid.groups()
                origin = line
            else:
                result.append((*valid.groups(), condition, number))
                condition = None
            continue
        if not condition and (rule.startswith(('-assume', '-identifiernamestring'))
                              or re.fullmatch(r'-keeppackagenames\b[\w\s$.,*?!]*', rule)):
            # An assumption allows R8 to remove more, in subclasses and superclasses outside the
            # library too. The others matter to a build that renames classes, and Exact renames none.
            omitted.append(line + ' ' + rule.split()[0])
            continue
        warning = r'(?:module-info|[\w$]+(?:\.[\w$*?]+)+)'
        kept = re.fullmatch(r'-keepattributes\s+([\w*]+(?:\s*,\s*[\w*]+)*)', rule)
        kept = kept and {name: attribute(name) for name in re.findall(r'[\w*]+', kept[1])}
        if not condition and re.fullmatch(rf'-dont(?:warn|note)\s+{warning}(?:\s*,\s*{warning})*', rule):
            # These filters name missing types, which have no program class owner.
            result.append((rule, '', None, number))
        elif not condition and kept and None not in kept.values():
            names = ','.join(filter(None, kept.values()))
            if 'EnclosingMethod' in names and 'InnerClasses' not in names:
                # R8 needs both. Libraries count on Android's default rules for the second one.
                names += ',InnerClasses'
            if names:
                result.append(('-keepattributes ' + names, '', None, number))
            if '' in kept.values():
                idle = [name for name in kept if not kept[name]]
                omitted.append(f"{line} -keepattributes {','.join(idle)}")
        else:
            unsupported = ','.join(name for name in kept or () if kept[name] is None)
            refuse(line, f'unsupported consumer rule {rule.split()[0]} {unsupported}'.rstrip(), 'Remove it or use a library-scoped keep rule')
            condition = None
            for i, extra in enumerate(rule.splitlines()[1:], 1):
                if extra.lstrip().startswith('@'):
                    refuse(f'{source}:{number + i}',
                           'unsupported consumer rule ' + extra.strip(), 'Remove the file include')
    if condition:
        refuse(origin, 'unpaired -if', 'Follow it with a keep rule')
    return result, omitted

def read_text(z, entry):
    """The bytes of an entry that this script parses.

    A small archive can hold a very large entry and declare a false size for it. A refusal ends the
    reading of the archive, as damaged data does.
    """
    limit = 1 << 20
    if entry.file_size > limit:
        raise ValueError(f'{entry.filename} is {entry.file_size} bytes, more than the limit of 1 MiB')
    # Some versions of zipfile unpack data of other methods whole, whatever the limit of the read.
    if entry.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED):
        raise ValueError(f'{entry.filename} has the compression method {entry.compress_type}, which Java cannot read')
    with z.open(entry) as f:
        # Without a limit, zipfile unpacks all the data before it compares the size.
        return f.read(limit)

rule_dirs = ('META-INF/proguard/', 'META-INF/com.android.tools/')
service_dir = 'META-INF/services/'
binary = re.compile(r'[a-zA-Z_$][\w$]*(?:\.[a-zA-Z_$][\w$]*)*')

def add_rules(source, data, jars):
    directives, omitted = consumer(source, data)
    if directives or omitted:
        rules.append(dict(source=source, scope=jars, directives=directives, omitted=omitted))

def targeted_rule(source, name):
    number = r'(\d+(?:\.\d+)*)'
    tag = re.fullmatch(rf'r8(?:-from-{number})?(?:-upto-{number})?', name)
    if not tag:
        if name.startswith('r8'):
            refuse(source, 'invalid R8 version folder', 'Name it r8, r8-from-<version> or r8-upto-<version>')
        return False
    if name == 'r8':
        return True
    if not version:
        jar = Path(os.environ.get('R8_JAR') or '/Applications/Android Studio.app/Contents/plugins/android/lib/r8.jar')
        if not jar.is_file():
            default = 'Library/Android/sdk' if sys.platform == 'darwin' else 'Android/Sdk'
            sdk = os.environ.get('ANDROID_HOME') or os.environ.get('ANDROID_SDK_ROOT')
            jar = Path(sdk or Path.home() / default) / 'cmdline-tools/latest/lib/r8.jar'
        found = None
        if jar.is_file():
            try:
                tool = subprocess.run(['java', '-cp', jar, 'com.android.tools.r8.R8', '--version'], capture_output=True)
                found = re.search(rb'R8 (\d+\.\d+\.\d+)', tool.stdout)
            except OSError:
                pass
            if not found:
                refuse(str(jar), 'cannot read the version of R8', 'Install a JDK or set R8_JAR to a valid R8')
        # Without R8 nothing shrinks. Every command then reads the rules for the newest one.
        version.extend(map(int, found[1].split(b'.')) if found else [float('inf')])
    low, high = tag.groups()
    return ((not low or version >= list(map(int, low.split('.'))))
            and (not high or version < list(map(int, high.split('.')))))

version = []
def metadata(z, source, jars):
    legacy = []
    targeted = []
    for e in z.infolist():
        n = e.filename
        if e.is_dir():
            continue
        if n.startswith(rule_dirs):
            if n.startswith(rule_dirs[0]):
                legacy.append(e)
            elif targeted_rule(source + '!/' + n, n.split('/')[2]):
                targeted.append(e)
        if n.startswith(service_dir):
            interface = n[len(service_dir):]
            member = source + '!/' + n
            if not binary.fullmatch(interface):
                refuse(member, 'invalid service name', 'Use a Java binary name')
                continue
            try:
                lines = read_text(z, e).decode().splitlines()
            except UnicodeError:
                refuse(member, 'invalid service descriptor', 'Supply UTF-8 text')
                continue
            for i, line in enumerate(lines, 1):
                name = line.partition('#')[0].strip()
                if not name:
                    continue
                if not binary.fullmatch(name):
                    refuse(f'{member}:{i}', 'invalid provider name', 'Use a Java binary name')
                else:
                    services.setdefault(interface, []).append(name)
                    origins[interface] = member
                    origins[name] = member
    for entry in targeted or legacy:
        add_rules(source + '!/' + entry.filename, read_text(z, entry), jars)

def notice(source, text):
    digest = hashlib.sha256(text).hexdigest()
    entry = scratch / digest
    if not entry.exists():
        notices.append(digest)
        with entry.open('xb') as f:
            f.writelines((source.encode(), b'\n', text, b'\n'))

# javac compiles this library's R class in its package (JLS 3.9).
reserved = '''abstract assert boolean break byte case catch char class const continue default do double else enum
extends final finally float for goto if implements import instanceof int interface long native new package private
protected public return short static strictfp super switch synchronized this throw throws transient try void volatile
while true false null _'''.split()

def resources(z, source, digest, xml, jars):
    entries = [e for e in z.infolist() if e.filename.startswith('res/') and not e.is_dir()]
    if not entries:
        return
    try:
        namespace = ET.fromstring(xml).get('package', '')
    except (ET.ParseError, ValueError, LookupError):
        return
    if (not re.fullmatch(r'[a-zA-Z_][a-zA-Z0-9_]*(?:[.][a-zA-Z_][a-zA-Z0-9_]*)+',namespace)
            or not set(reserved).isdisjoint(namespace.split('.'))):
        found = f'package {namespace!r}' if namespace else 'no package'
        refuse(source + '!/AndroidManifest.xml', 'expected an Android library package, found ' + found,
               'Set a qualified package name without Java keywords')
    pins.append(dict(key=namespace, digest=digest, via=source))
    # AAPT2 generates this library's R classes after staging.
    jars['res'] = digest
    classes[digest] = []
    base = out and out / '.resources' / digest
    extract = base and not base.exists() and not refusals
    for e in entries:
        name = e.filename
        if not (re.fullmatch(r'res/(?:values|anim|animator|color|drawable|font|interpolator|layout|menu|mipmap|navigation|raw|transition|xml)(?:-[a-zA-Z0-9_+-]+)?/[a-zA-Z0-9_+-]+(?:[.]9)?[.](?:xml|png|jpg|jpeg|webp|gif|ttf|otf|json|txt|ogg|wav|mp3)', name)
                or re.fullmatch(r'res/raw(?:-[a-zA-Z0-9_+-]+)?/[a-zA-Z0-9_]+(?:[.]binarypb)?', name)):
            refuse(source + '!/' + name, 'unsupported Android resource path', 'Use a library with supported resource paths')
            continue
        if not extract:
            continue
        target = base / name
        target.parent.mkdir(parents=True, exist_ok=True)
        with target.open('xb') as f:
            f.write(z.read(e))

def library(source, data, via, module=None, version=None, digest=None, product=False):
    jars = {}
    digest = digest or hashlib.sha256(data).hexdigest()
    artifacts.append(dict(path=source, module=module, version=version, via=via,
                          digest=digest, jars=jars))
    stage(source, data, jars, digest, product or module)
    return jars

# Archives repeat a library for each ABI. An app has the arm64-v8a one.
def native(source, entry, data):
    name = entry.rpartition('/')[2]
    if not re.fullmatch(r'jni/arm64-v8a/lib[\w.+-]+\.so', entry, re.ASCII) or name.lower().startswith('libexact_'):
        return refuse(source + '!/' + entry, 'unsupported native library name', 'Use a library with files named jni/arm64-v8a/lib<name>.so. The prefix libexact_ is reserved')
    owner = artifacts[-1]
    key = f"{owner['module']}:{owner['version']}" if owner['module'] else owner['via']
    natives.append(dict(source=source + '!/' + entry, owner=key, entry=entry, digest=hashlib.sha256(data).hexdigest()))
    target = out and out / 'jni' / name
    if target and not target.exists():
        target.parent.mkdir(exist_ok=True)
        target.write_bytes(data)

def asset(source, entry, data):
    digest = hashlib.sha256(data).hexdigest()
    assets.append(dict(source=source + '!/' + entry, entry=entry, digest=digest))
    if scratch:
        (scratch / ('asset-' + digest)).write_bytes(data)

def stage(source, data, jars, digest=None, product=False, member=None):
    if not member and Path(source).suffix not in ('.jar', '.aar'):
        return refuse(source, 'unsupported Android runtime artifact', 'Supply a JAR or AAR')
    try:
        archive = zipfile.ZipFile(io.BytesIO(data))
    except (zipfile.BadZipFile, ValueError) as error:
        return refuse(source, str(error), 'Supply a valid JAR or AAR')
    try:
        with archive as z:
            extract(z, source, data, jars, digest, product, member)
    except (zipfile.BadZipFile, RuntimeError, zlib.error, EOFError, ValueError) as error:
        refuse(source, str(error), 'Supply a valid JAR or AAR')

def extract(z, source, data, jars, digest, product, member):
    names = z.namelist()
    metadata(z, source, jars)
    if source.endswith('.jar'):
        # R8 reads an extension in any case.
        definitions = sorted(n[:-6].replace('/', '.') for n in names
                             if n.lower().endswith('.class') and n != 'module-info.class'
                             and not n.startswith('META-INF/'))
        if not definitions:
            used = member and names or any(n.startswith(rule_dirs + (service_dir,)) for n in names)
            if (product or used) and all(n.startswith('META-INF/') for n in names):
                return
            return refuse(source, 'expected a compiled Android library', 'Supply a JAR with compiled classes')
        digest = digest or hashlib.sha256(data).hexdigest()
        jars[member or source] = digest
        classes[digest] = definitions
        if not out or digest == host:
            return
        target = out / (digest+'.jar')
        if not target.exists():
            # Another reader could find other entries in the original bytes. R8 also finds
            # embedded options by itself, and only the resolved ones may reach it.
            with zipfile.ZipFile(target, 'x') as jar:
                for name, entry in {e.filename: e for e in z.infolist()}.items():
                    if not name.startswith(rule_dirs + (service_dir,)):
                        jar.writestr(entry, z.read(entry), zipfile.ZIP_STORED)
        return
    if len(names) != len(set(names)) or 'AndroidManifest.xml' not in names:
        refuse(source, 'expected unique Android library entries and manifest', 'Supply a valid AAR with AndroidManifest.xml')
    else:
        xml = read_text(z, z.getinfo('AndroidManifest.xml'))
        manifests.append((source + '!/AndroidManifest.xml', list(xml), digest))
        resources(z, source, digest, xml, jars)
    declared = {}
    abis = {e.filename.split('/')[1] for e in z.infolist() if e.file_size and e.filename.startswith('jni/') and e.filename.endswith('.so')}
    if abis and 'arm64-v8a' not in abis:
        refuse(source, 'no native library for arm64-v8a, only ' + ', '.join(sorted(abis)), 'Use a library that supports 64-bit Arm')
    for entry in z.infolist():
        n = entry.filename
        if n.startswith('assets/') and not entry.is_dir():
            # Android's packager drops hidden files and folders.
            if not re.search(r'/\.[^./]', n):
                asset(source, n, z.read(entry))
            continue
        if entry.is_dir() or n.startswith(('META-INF/', 'res/')) or not entry.file_size:
            continue
        # Prefab files are for the C++ builds of other libraries.
        if n.startswith(('prefab/', 'jni/')) and not n.startswith('jni/arm64-v8a/'):
            continue
        # The JSON file only tells where each license starts in the text.
        if n in ('AndroidManifest.xml', 'R.txt', 'public.txt', 'lint.jar', 'annotations.zip', 'third_party_licenses.json'):
            continue
        # Hints for the compiler at installation, and code for the layout inspector.
        if n in ('baseline-prof.txt', 'inspector.jar'):
            continue
        member = source + '!/' + n
        if n == 'proguard.txt':
            add_rules(member, read_text(z, entry), jars)
        elif re.fullmatch(r'third_party_licenses\.txt|(?:LICENSE|NOTICE)(?:\.txt)?', n):
            if out:
                notice(source, z.read(entry))
        elif n == 'classes.jar' or n.startswith('libs/') and n.endswith('.jar'):
            stage(member, z.read(entry), jars, product=product, member=n)
        elif n.startswith('aidl/') and (names := parcelables(read_text(z, entry))):
            declared[member] = names
        elif n.startswith('jni/'):
            native(source, n, z.read(entry))
        else:
            kind = 'AIDL files that define an interface or fields' if n.startswith('aidl/') else 'this entry'
            refuse(member, 'unsupported Android library contribution', 'Use a library without ' + kind)
    compiled = {name for jar in jars.values() for name in classes[jar]}
    for member, names in declared.items():
        for name in names:
            if name not in compiled:
                refuse(member, f'no class {name} in this archive', 'Use a library that includes the classes of its AIDL files')

def parcelables(data):
    """The classes that an AIDL file declares as parcelable, if it declares nothing else.

    Such a file only helps to compile other AIDL files, and the build compiles none.
    """
    text = re.sub(r'//[^\n]*|/\*.*?\*/', ' ', data.decode('utf-8', 'replace'), flags=re.S)
    file = re.fullmatch(r'\s*package\s+([\w.]+)\s*;((?:\s*(?:@\w+\s+)*parcelable\s+[\w.]+\s*;)+)\s*', text)
    return file and [f'{file[1]}.{name.replace(".", "$")}' for name in re.findall(r'parcelable\s+([\w.]+)', file[2])]

def locked(graph):
    root = ET.parse(scratch/'SDK/gradle/verification-metadata.xml')
    if root.findtext('{*}configuration/{*}verify-metadata') != 'true' or root.find('{*}configuration/{*}trusted-artifacts/{*}trust') is not None:
        raise ValueError('enable verification of all Android SDK dependency metadata')
    hashes = {}
    metadata = set()
    for c in root.findall('{*}components/{*}component'):
        key = (c.get('group') + ':' + c.get('name'), c.get('version'))
        for artifact in c.findall('{*}artifact'):
            name = artifact.get('name')
            digest = artifact.find('{*}sha256')
            if digest is None:
                continue
            hashes[key, name] = digest.get('value')
            if name.endswith(('.module','.pom')):
                metadata.add(key)
    for dep in graph['dependencies']:
        path = Path(dep['file'])
        data = path.read_bytes()
        digest = hashlib.sha256(data).hexdigest()
        key = (dep['module'], dep['version'])
        if key not in metadata or hashes.get((key, path.name)) != digest:
            raise ValueError('expected locked SHA-256 for metadata and binary of ' + dep['via'])
        if dep['module'] == kotlin and not host:
            raise ValueError(dep['via'] + ' requires KOTLIN_STDLIB. Supply the host runtime.')
        library(path.name, data, dep['via'], *key, digest=digest)
    product = Path(graph['product'])
    library(product.name, product.read_bytes(), 'android/SDK/' + product.name, product=True)

def reach(key, edges):
    found = set()
    pending = [key]
    while pending:
        key = pending.pop()
        if key not in found:
            found.add(key)
            pending.extend(edges.get(key, []))
    return found

runtime = os.environ.get('KOTLIN_STDLIB')
if out and runtime and not host:
    if not Path(runtime).is_file():
        sys.exit('Missing kotlin-stdlib.jar. Install Kotlin or set KOTLIN_STDLIB to the host runtime JAR.')
    data = Path(runtime).read_bytes()
    host = hashlib.sha256(data).hexdigest()
    with zipfile.ZipFile(io.BytesIO(data)) as jar:
        manifest = jar.read('META-INF/MANIFEST.MF').decode()
        kotlin_version = re.search(r'^Implementation-Version: (\S+)', manifest, re.M)
    library('kotlin-stdlib.jar', data, 'KOTLIN_STDLIB', kotlin,
            kotlin_version.group(1).split('-release-')[0] if kotlin_version else 'unknown', digest=host)
for path in map(Path, sys.argv[4:]):
    if path.name == 'AndroidManifest.xml':
        manifests.append((path.name, list(path.read_bytes()), None))
    else:
        library(path.name, path.read_bytes(), 'android/' + path.name)
uses = {}
if scratch and (scratch/'graph.json').is_file():
    graph = json.loads((scratch/'graph.json').read_text())
    locked(graph)
    uses = graph['edges']
users = {}
for user, used in uses.items():
    for key in used:
        users.setdefault(key, []).append(user)
# A rule reaches what its library depends on and what depends on it. The SDK product uses every
# library of its project. An archive beside it names no dependencies, so it counts as using all.
owners = {id(a['jars']): a['module'] for a in artifacts}
for rule in rules:
    key = owners[id(rule['scope'])]
    near = key and reach(key, uses) | reach(key, users)
    digests = {d for a in artifacts if not (near and a['module']) or a['module'] in near for d in a['jars'].values()}
    rule['scope'] = sorted(digests if near else digests | ({host} - {''}))
print(json.dumps(dict(manifests=manifests, refusals=refusals, pins=pins, notices=notices, natives=natives, assets=assets,
                      runtime=dict(artifacts=artifacts, classes=classes, rules=rules, services=services, origins=origins))))
