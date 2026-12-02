"""Generate portable filename hints from a NAM Catalog name-registry.json and the curated IR vocabulary."""
import argparse
import json
from pathlib import Path
import re


IR_VOCABULARY = Path(__file__).with_name('ir-vocabulary.json')


def normalized(value):
    return re.sub(r'[^a-z0-9]+', ' ', value.lower()).strip()


def model_label(value):
    # The catalog shortens this VOX channel name to keep filenames portable.
    return re.sub(r'(\bVOX AC30 )TB\b', r'\1Top Boost', value)


def ir_hints(registry, tables, ir):
    """IR names follow no shared grammar, so only registry entries that name real gear carry over."""
    rows = {}
    def add(key, token, label):
        rows.setdefault((key, normalized(token)), (key, token, label))
    # A trailing # stands for the numbered variants of a token: Pz#, Pz, Pz1 ... Pz9.
    for key, token, label in ir['hints'] + ir['knobLikeGear']:
        for variant in [token[:-1] + suffix for suffix in ['', *'123456789']] if token.endswith('#') else [token]:
            add(key, variant, label)
    for key, token, label in tables['settings'].values():
        if key == 'speaker':
            add(key, token, label)
    for token, item in registry.get('cab_standard', {}).get('mics', {}).items():
        label = item['desc'][0].upper() + item['desc'][1:]
        # Creator blends and chains describe NAM captures; bare numbers are too ambiguous in free-form names.
        if '+' in token or 'creator' in label.lower():
            continue
        for alias in [token, *item.get('aliases', [])]:
            if not normalized(alias).isdigit():
                add('mic/cab', alias, label)
    return list(rows.values())


def generate(registry, ir=None):
    ir = json.loads(IR_VOCABULARY.read_text(encoding='utf-8')) if ir is None else ir
    tables = {k: {} for k in ['vendors', 'creators', 'settings', 'gains', 'compactModels', 'exportMakes', 'exportModels']}
    def add(table, key, token, label):
        if token:
            tables[table][(key, normalized(token))] = (key, token, label)
    vendor_codes = {}
    for section in ['amp_vendors', 'pedal_vendors', 'preamp_vendors']:
        for name, item in registry.get(section, {}).items():
            if name == 'Unknown':
                continue
            aliases = [name, item.get('code3'), item.get('filename_name'), *item.get('aliases', [])]
            vendor_codes.setdefault(name, set()).update(a for a in aliases if a)
            for alias in aliases:
                add('vendors', 'vendor', alias, name)
            if section != 'pedal_vendors':
                make = item.get('code3') or item.get('filename_name')
                if make and make.isalnum():
                    add('exportMakes', 'vendor', make, name)
    export = registry.get('export', {})
    makes = {code: name for name, code in export.get('make_codes', {}).items()}
    for code, name in makes.items():
        if name != 'Dual rig':
            add('vendors', 'vendor', code, name)
        add('exportMakes', 'vendor', code, name)
    for alias, code in export.get('make_aliases', {}).items():
        if code in makes:
            add('exportMakes', 'vendor', alias, makes[code])
    for code, name in [('HWTT', 'Hiwatt'), ('CRR', 'Carr'), ('MAGN', 'Magnatone'), ('Mesa', 'Mesa Boogie')]:
        add('vendors', 'vendor', code, name)
    add('vendors', 'vendor', 'Thermionic Culture', 'Thermionic Culture')
    for name, item in registry.get('nam_vendors', {}).items():
        for alias in [name, item.get('code3'), *item.get('aliases', [])]:
            add('creators', 'platform' if item.get('kind') == 'platform' else 'creator', alias, name)
    categories = {'channel_voice': 'channel', 'eq': 'eq', 'pedal': 'chain', 'knob': 'settings', 'other': 'settings', 'mic_cab': 'mic/cab'}
    # Cab-standard entries supply richer typed labels than the flat token index.
    typed = {token for section in ['cabs', 'cab_variants', 'speakers', 'mics', 'positions']
             for token in registry.get('cab_standard', {}).get(section, {})}
    for section, values in registry.get('setting_tokens', {}).items():
        for token, label in values.items():
            if section in ['mic_cab', 'knob'] and token in typed:
                continue
            add('settings', categories[section], token, label[0].upper() + label[1:])
    for section, key in [('cabs', 'mic/cab'), ('cab_variants', 'mic/cab'), ('speakers', 'speaker'), ('mics', 'mic/cab'), ('positions', 'mic/cab')]:
        for token, item in registry.get('cab_standard', {}).get(section, {}).items():
            for alias in [token, *item.get('aliases', [])]:
                add('settings', key, alias, item['desc'][0].upper() + item['desc'][1:])
    # Common IR spellings retained alongside the current NAM naming convention.
    for token, label in [('G12H30', 'Celestion G12H30'), ('G12M65', 'Celestion G12M-65 Creamback'),
                         ('G12-65', 'Celestion G12-65'), ('EV12L', 'Electro-Voice EVM12L'),
                         ('C12N', 'Jensen C12N'), ('P12R', 'Jensen P12R'), ('WGS', 'Warehouse Guitar Speakers')]:
        add('settings', 'speaker', token, label)
    for token, label in [('Mesa2x12 V30', 'Mesa 2x12 with Vintage 30'), ('Marshall4x12 M25', 'Marshall 4x12 with G12M25'),
                         ('Top Boost', 'Top-boost channel'), ('Texas Flood', 'Creator Texas Flood setting'), ('El Mocambo', 'Creator El Mocambo setting')]:
        add('settings', 'channel' if token == 'Top Boost' else 'settings' if ' ' in token and token in ['Texas Flood', 'El Mocambo'] else 'mic/cab', token, label)
    for token in ['O808', 'OD808']:
        add('settings', 'chain', token, 'Maxon OD808 in the captured chain')
    add('settings', 'settings', 'Beano', 'Beano setting')
    for token, label in registry.get('gain', {}).get('aliases', {}).items():
        add('gains', 'gain', token, 'Edge of breakup' if label == 'Edge' else label)
    for value in registry.get('gain', {}).get('categories', []):
        add('gains', 'gain', value, 'Edge of breakup' if value == 'Edge' else value)
    for value in ['Boost', 'Overdrive', 'Distortion', 'Fuzz', 'Compression', 'Saturation', 'Color']:
        add('gains', 'gain', value, value)
    for name, token in export.get('model_codes', {}).items():
        add('compactModels', 'model', token, model_label(name))
    export_models = {token: name for name, token in export.get('model_codes', {}).items()}
    export_models.update(export.get('model_names', {}))
    for alias, token in export.get('model_aliases', {}).items():
        if token in export_models:
            export_models[alias] = export_models[token]
    preamps = registry.get('preamp_models', {})
    for token, name in export_models.items():
        add('exportModels', 'outboard' if name in preamps else 'model', token, model_label(name))
    for name in preamps:
        add('exportModels', 'outboard', name, name)
    models, originals = {}, {}
    def model_alias(target, token, label, vendor, priority):
        token = normalized(token)
        if len(token) < 3:
            return
        previous = target.get(token)
        if previous is None or priority < previous[0]:
            target[token] = (priority, {(model_label(label), vendor)})
        elif priority == previous[0]:
            previous[1].add((model_label(label), vendor))
    identities = {}
    for section in ['amp_models', 'pedal_models', 'preamp_models']:
        for name, item in registry.get(section, {}).items():
            brand, model = item['brand'], item['model']
            identities[name] = (name, brand)
            model_alias(models, name, name, brand, 0)
            for code in vendor_codes.get(brand, [brand]):
                model_alias(models, code + ' ' + model, name, brand, 1)
                expanded = model_label(brand + ' ' + model)[len(brand) + 1:]
                model_alias(models, code + ' ' + expanded, name, brand, 1)
            for alias in item.get('aliases', []):
                model_alias(models, alias, name, brand, 2)
            for alias in item.get('original_names', []):
                model_alias(originals, alias, name, brand, 0)
    for code, item in registry.get('dual_amps', {}).items():
        label = item['amp1'] + ' + ' + item['amp2']
        for token in [code, label, *item.get('aliases', [])]:
            model_alias(models, token, label, '', 0)
    for alias, name in registry.get('alias_index', {}).items():
        if name in identities:
            label, vendor = identities[name]
            model_alias(originals, alias, label, vendor, 1)
    model_alias(models, 'Culture Vulture', 'Thermionic Culture Culture Vulture', 'Thermionic Culture', 0)
    # Function words such as "Distortion" are Gain/Function values and folder names, not model names.
    for _, token, _ in tables['gains'].values():
        originals.pop(normalized(token), None)
    q = lambda value: json.dumps(value, ensure_ascii=True)
    lines = ['#pragma once', '// Generated by scripts/generate-filename-vocabulary.py from the NAM Catalog registry.',
             '// Hints describe names, never verified equipment or changes to the captured sound.',
             'namespace nam_library { namespace filename_hints {',
             'struct Alias { const char* key; const char* token; const char* label; };']
    for name, entries in tables.items():
        lines.append('inline constexpr Alias ' + name + '[] = {')
        for entry in sorted(entries.values(), key=lambda row: (row[0], normalized(row[1]))):
            lines.append('  {' + ', '.join(q(v) for v in entry) + '},')
        lines.append('};')
    # Makers that only publish cabinets type their whole folder, whatever a pack is called.
    categories = ir['categories'] + [['folder', token, 'Cabinet'] for _, token, _ in ir['cabinetCreators'] if len(token) > 3]
    for name, entries in [('irVendors', ir['vendors']), ('irCreators', ir['cabinetCreators'] + ir['creators']),
                          ('gearHints', ir['gear']), ('irHints', ir_hints(registry, tables, ir)),
                          ('irMicCodes', ir['micCodes']), ('irCategories', categories)]:
        lines.append('inline constexpr Alias ' + name + '[] = {')
        for entry in entries:
            lines.append('  {' + ', '.join(q(v) for v in entry) + '},')
        lines.append('};')
    lines.append('struct ModelAlias { const char* token; const char* label; const char* vendor; };')
    for name, entries in [('models', models), ('originalModels', originals)]:
        lines.append('inline constexpr ModelAlias ' + name + '[] = {')
        for token, (_, candidates) in sorted(entries.items(), key=lambda pair: (-len(pair[0]), pair[0])):
            if len(candidates) == 1:
                label, vendor = next(iter(candidates))
                lines.append('  {' + ', '.join(q(v) for v in [token, label, vendor]) + '},')
        lines.append('};')
    for name, entries in [('irModels', ir['models']), ('modelFamilies', ir['modelFamilies'])]:
        lines.append('inline constexpr ModelAlias ' + name + '[] = {')
        for entry in entries:
            lines.append('  {' + ', '.join(q(v) for v in entry) + '},')
        lines.append('};')
    return '\n'.join(lines + ['} } // namespace nam_library::filename_hints', ''])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('registry', type=Path)
    parser.add_argument('--output', type=Path, default=Path(__file__).resolve().parents[1] / 'NeuralAmpModeler/FilenameHintVocabulary.h')
    args = parser.parse_args()
    registry = json.loads(args.registry.read_text(encoding='utf-8-sig'))
    if registry.get('schema_version') != 1:
        parser.error('expected NAM Catalog registry schema_version 1')
    content = generate(registry)
    with args.output.open('w', encoding='utf-8', newline='\n') as output:
        output.write(content)


if __name__ == '__main__':
    main()
