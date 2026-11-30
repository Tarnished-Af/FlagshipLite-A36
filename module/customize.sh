#!/system/bin/sh

[ -d "$MODPATH/system" ] || abort "! Module payload is incomplete"

# --- BEGIN floating_feature patcher ---
ff_cleanup_tmp() {
  rm -f "${_ff_work:-}" "${_ff_next:-}" "${_ff_tsv_norm:-}" 2>/dev/null || true
}

ff_fail() {
  ff_cleanup_tmp
  if [ -n "${_ff_out:-}" ]; then
    rm -f "$_ff_out" 2>/dev/null || true
  fi
  abort "$1"
  return 1
}

ff_is_valid_tag() {
  case "$1" in
    ''|[!A-Za-z_]*) return 1 ;;
    *[!A-Za-z0-9_.-]*) return 1 ;;
    *) return 0 ;;
  esac
}

ff_check_entities() {
  _ff_chk="$1"
  while :; do
    case "$_ff_chk" in
      *'&'*)
        _ff_after_amp="${_ff_chk#*&}"
        case "$_ff_after_amp" in
          *';'*) ;;
          *) return 1 ;;
        esac
        _ff_ent="${_ff_after_amp%%;*}"
        case "$_ff_ent" in
          amp|lt|gt|quot|apos) ;;
          '#x'*)
            _ff_hex="${_ff_ent#\#x}"
            case "$_ff_hex" in
              ''|*[!0-9A-Fa-f]*) return 1 ;;
            esac
            ;;
          '#'*)
            _ff_dec="${_ff_ent#\#}"
            case "$_ff_dec" in
              ''|*[!0-9]*) return 1 ;;
            esac
            ;;
          *) return 1 ;;
        esac
        _ff_chk="${_ff_after_amp#*;}"
        ;;
      *) return 0 ;;
    esac
  done
}

ff_trim_ws() {
  _ff_trim="$1"
  while :; do
    case "$_ff_trim" in
      ' '*|'	'*) _ff_trim="${_ff_trim#[ 	]}" ;;
      *) break ;;
    esac
  done
  while :; do
    case "$_ff_trim" in
      *' '|*'	') _ff_trim="${_ff_trim%[ 	]}" ;;
      *) break ;;
    esac
  done
}

ff_xml_escape() {
  printf '%s\n' "$1" | sed 's/&/\&amp;/g; s/</\&lt;/g; s/>/\&gt;/g'
}

ff_sed_escape() {
  printf '%s\n' "$1" | sed 's/\\/\\\\/g; s/&/\\&/g; s/|/\\|/g'
}

ff_escape_key_re() {
  printf '%s\n' "$1" | sed 's/\./\\./g'
}

ff_count_key() {
  _ff_ck_file="$1"
  _ff_ck_re="$2"
  _ff_ck_pat="^[ 	]*<${_ff_ck_re}>[^<]*</${_ff_ck_re}>[ 	]*$|^[ 	]*<${_ff_ck_re}[ 	]*/>[ 	]*$"
  _ff_ck_cnt=$(grep -Ec "$_ff_ck_pat" "$_ff_ck_file")
  _ff_ck_rc=$?
  [ "$_ff_ck_rc" -le 1 ] || return 1
  printf '%s' "$_ff_ck_cnt" | tr -d ' \t\r\n'
}

ff_validate_xml() {
  _ff_vfile="$1"
  _ff_seen_root=0
  _ff_in_comment=0
  _ff_lineno=0
  _ff_val_err=""

  while IFS= read -r _ff_line || [ -n "$_ff_line" ]; do
    _ff_lineno=$((_ff_lineno + 1))
    ff_trim_ws "$_ff_line"

    while [ -n "$_ff_trim" ]; do
      if [ "$_ff_in_comment" -eq 1 ]; then
        case "$_ff_trim" in
          *'-->'*)
            _ff_in_comment=0
            ff_trim_ws "${_ff_trim#*-->}"
            continue
            ;;
          *)
            _ff_trim=""
            break
            ;;
        esac
      fi

      case "$_ff_trim" in
        '<!--'*)
          case "$_ff_trim" in
            *'-->'*)
              ff_trim_ws "${_ff_trim#*-->}"
              continue
              ;;
            *)
              _ff_in_comment=1
              _ff_trim=""
              break
              ;;
          esac
          ;;
        '<?xml'*)
          if [ "$_ff_seen_root" -ne 0 ]; then
            _ff_val_err="misplaced XML declaration at line $_ff_lineno"
            return 1
          fi
          case "$_ff_trim" in
            '<?xml?>'*|'<?xml '*'?>'*|'<?xml	'*'?>'*)
              _ff_pi="${_ff_trim%%'?>'*}"
              case "${_ff_pi#<}" in
                *'<'*)
                  _ff_val_err="malformed XML declaration at line $_ff_lineno"
                  return 1
                  ;;
              esac
              ff_trim_ws "${_ff_trim#*'?>'}"
              continue
              ;;
            *)
              _ff_val_err="malformed XML declaration at line $_ff_lineno"
              return 1
              ;;
          esac
          ;;
        '<?'*)
          _ff_val_err="unclosed or invalid processing instruction at line $_ff_lineno"
          return 1
          ;;
        '<SecFloatingFeatureSet>')
          if [ "$_ff_seen_root" -ne 0 ]; then
            _ff_val_err="duplicate or misplaced <SecFloatingFeatureSet> at line $_ff_lineno"
            return 1
          fi
          _ff_seen_root=1
          _ff_trim=""
          break
          ;;
        '</SecFloatingFeatureSet>')
          if [ "$_ff_seen_root" -ne 1 ]; then
            _ff_val_err="unexpected </SecFloatingFeatureSet> at line $_ff_lineno"
            return 1
          fi
          _ff_seen_root=2
          _ff_trim=""
          break
          ;;
        *)
          if [ "$_ff_seen_root" -ne 1 ]; then
            _ff_val_err="content outside root element at line $_ff_lineno"
            return 1
          fi
          case "$_ff_trim" in
            '<'*'/>')
              _ff_sc_inner="${_ff_trim#<}"
              _ff_sc_inner="${_ff_sc_inner%/>}"
              ff_trim_ws "$_ff_sc_inner"
              if ! ff_is_valid_tag "$_ff_trim"; then
                _ff_val_err="malformed self-closing tag at line $_ff_lineno"
                return 1
              fi
              _ff_trim=""
              break
              ;;
            '<'*'>')
              _ff_rest="${_ff_trim#<}"
              case "$_ff_rest" in
                *'>'*) ;;
                *)
                  _ff_val_err="malformed tag at line $_ff_lineno"
                  return 1
                  ;;
              esac
              _ff_tag="${_ff_rest%%>*}"
              if ! ff_is_valid_tag "$_ff_tag"; then
                _ff_val_err="invalid or unbalanced tag '$_ff_tag' at line $_ff_lineno"
                return 1
              fi
              _ff_after="${_ff_rest#*>}"
              _ff_close="</${_ff_tag}>"
              case "$_ff_after" in
                *"$_ff_close") ;;
                *)
                  _ff_val_err="unclosed or mismatched tag <$_ff_tag> at line $_ff_lineno"
                  return 1
                  ;;
              esac
              _ff_inner="${_ff_after%"$_ff_close"}"
              case "$_ff_inner" in
                *'<'*|*'>'*)
                  _ff_val_err="unescaped angle bracket or nested tag in <$_ff_tag> at line $_ff_lineno"
                  return 1
                  ;;
              esac
              if ! ff_check_entities "$_ff_inner"; then
                _ff_val_err="unescaped ampersand or invalid entity in <$_ff_tag> at line $_ff_lineno"
                return 1
              fi
              _ff_trim=""
              break
              ;;
            *)
              _ff_val_err="malformed XML syntax at line $_ff_lineno"
              return 1
              ;;
          esac
          ;;
      esac
    done
  done < "$_ff_vfile"

  if [ "$_ff_in_comment" -ne 0 ]; then
    _ff_val_err="unclosed XML comment at EOF"
    return 1
  fi
  if [ "$_ff_seen_root" -ne 2 ]; then
    _ff_val_err="missing or incomplete <SecFloatingFeatureSet> root element"
    return 1
  fi
  return 0
}

ff_normalize_file() {
  _ff_src="$1"
  _ff_dst="$2"
  _ff_bom=$(printf '\357\273\277')
  tr -d '\r' < "$_ff_src" | sed "1s/^${_ff_bom}//" > "${_ff_dst}.raw" || return 1
  : > "$_ff_dst" || return 1
  while IFS= read -r _ff_l || [ -n "$_ff_l" ]; do
    printf '%s\n' "$_ff_l"
  done < "${_ff_dst}.raw" > "$_ff_dst"
  _ff_rc=$?
  rm -f "${_ff_dst}.raw" 2>/dev/null || true
  return "$_ff_rc"
}

ff_patch_file() {
  _ff_in="$1"
  _ff_tsv="$2"
  _ff_out="$3"
  _ff_work=""
  _ff_next=""
  _ff_tsv_norm=""

  [ -n "$_ff_in" ] && [ -f "$_ff_in" ] && [ -r "$_ff_in" ] || ff_fail "! Missing or unreadable input XML: ${_ff_in:-<empty>}" || return 1
  [ -n "$_ff_tsv" ] && [ -f "$_ff_tsv" ] && [ -r "$_ff_tsv" ] || ff_fail "! Missing or unreadable patch TSV: ${_ff_tsv:-<empty>}" || return 1
  [ -n "$_ff_out" ] || ff_fail "! Output XML path is empty" || return 1

  case "$_ff_out" in
    */*)
      _ff_out_dir="${_ff_out%/*}"
      [ -n "$_ff_out_dir" ] || _ff_out_dir="/"
      ;;
    *) _ff_out_dir="." ;;
  esac
  mkdir -p "$_ff_out_dir" || ff_fail "! Cannot create output directory: $_ff_out_dir" || return 1
  rm -f "$_ff_out" 2>/dev/null || true

  if [ -n "${TMPDIR:-}" ] && [ -d "$TMPDIR" ] && [ -w "$TMPDIR" ]; then
    _ff_tmp_base="$TMPDIR/.ff_patch.$$"
  elif [ -d /tmp ] && [ -w /tmp ]; then
    _ff_tmp_base="/tmp/.ff_patch.$$"
  else
    _ff_tmp_base="$_ff_out_dir/.ff_patch.$$"
  fi
  _ff_work="${_ff_tmp_base}.work.xml"
  _ff_next="${_ff_tmp_base}.next.xml"
  _ff_tsv_norm="${_ff_tmp_base}.patch.tsv"

  ff_normalize_file "$_ff_in" "$_ff_work" || ff_fail "! Failed reading input XML: $_ff_in" || return 1
  if ! ff_validate_xml "$_ff_work"; then
    ff_fail "! Input XML is malformed: ${_ff_val_err:-unknown error}" || return 1
  fi

  ff_normalize_file "$_ff_tsv" "$_ff_tsv_norm" || ff_fail "! Failed reading patch TSV: $_ff_tsv" || return 1
  _ff_tab=$(printf '\t')
  IFS= read -r _ff_hdr < "$_ff_tsv_norm" || ff_fail "! Patch TSV is empty: $_ff_tsv" || return 1
  if [ "$_ff_hdr" != "KEY${_ff_tab}ACTION${_ff_tab}VALUE" ]; then
    ff_fail "! Invalid patch TSV header (expected KEY<TAB>ACTION<TAB>VALUE)" || return 1
  fi

  _ff_indent=$(sed -n 's/^\([ 	][ 	]*\)<SEC_.*$/\1/p' "$_ff_work" | head -n 1)
  [ -n "$_ff_indent" ] || _ff_indent="    "
  _ff_nl='
'

  _ff_row_idx=0
  while IFS="$_ff_tab" read -r _ff_key _ff_act _ff_val || [ -n "${_ff_key}${_ff_act}${_ff_val}" ]; do
    _ff_row_idx=$((_ff_row_idx + 1))
    [ "$_ff_row_idx" -eq 1 ] && continue
    [ -n "${_ff_key}${_ff_act}${_ff_val}" ] || continue

    if ! ff_is_valid_tag "$_ff_key"; then
      ff_fail "! Invalid key '$_ff_key' at patch row $_ff_row_idx" || return 1
    fi
    case "$_ff_act" in
      set|add|remove) ;;
      *) ff_fail "! Invalid action '$_ff_act' for key '$_ff_key' at patch row $_ff_row_idx" || return 1 ;;
    esac

    _ff_key_re=$(ff_escape_key_re "$_ff_key")
    _ff_count=$(ff_count_key "$_ff_work" "$_ff_key_re") || ff_fail "! Failed scanning key '$_ff_key'" || return 1

    if [ "$_ff_count" -gt 1 ]; then
      ff_fail "! Patch key '$_ff_key' matched $_ff_count times (expected at most 1)" || return 1
    fi

    case "$_ff_act" in
      set|add)
        _ff_xml_val=$(ff_xml_escape "$_ff_val") || ff_fail "! Failed XML-escaping value for '$_ff_key'" || return 1
        _ff_sed_val=$(ff_sed_escape "$_ff_xml_val") || ff_fail "! Failed sed-escaping value for '$_ff_key'" || return 1
        if [ "$_ff_count" -eq 1 ]; then
          sed \
            -e "s|^\([ 	]*\)<${_ff_key_re}>[^<]*</${_ff_key_re}>\([ 	]*\)$|\1<${_ff_key}>${_ff_sed_val}</${_ff_key}>\2|" \
            -e "s|^\([ 	]*\)<${_ff_key_re}[ 	]*/>\([ 	]*\)$|\1<${_ff_key}>${_ff_sed_val}</${_ff_key}>\2|" \
            "$_ff_work" > "$_ff_next" || ff_fail "! Failed updating key '$_ff_key'" || return 1
        else
          sed "s|^\([ 	]*\)</SecFloatingFeatureSet>\([ 	]*\)$|${_ff_indent}<${_ff_key}>${_ff_sed_val}</${_ff_key}>\\${_ff_nl}\1</SecFloatingFeatureSet>\2|" \
            "$_ff_work" > "$_ff_next" || ff_fail "! Failed adding key '$_ff_key'" || return 1
        fi
        mv -f "$_ff_next" "$_ff_work" || ff_fail "! Failed staging update for '$_ff_key'" || return 1
        ;;
      remove)
        if [ "$_ff_count" -eq 1 ]; then
          sed \
            -e "/^[ 	]*<${_ff_key_re}>[^<]*<\/${_ff_key_re}>[ 	]*$/d" \
            -e "/^[ 	]*<${_ff_key_re}[ 	]*\/>[ 	]*$/d" \
            "$_ff_work" > "$_ff_next" || ff_fail "! Failed removing key '$_ff_key'" || return 1
          mv -f "$_ff_next" "$_ff_work" || ff_fail "! Failed staging removal for '$_ff_key'" || return 1
        fi
        ;;
    esac
  done < "$_ff_tsv_norm"

  if ! ff_validate_xml "$_ff_work"; then
    ff_fail "! Patched XML is not well-formed: ${_ff_val_err:-unknown error}" || return 1
  fi

  _ff_row_idx=0
  while IFS="$_ff_tab" read -r _ff_key _ff_act _ff_val || [ -n "${_ff_key}${_ff_act}${_ff_val}" ]; do
    _ff_row_idx=$((_ff_row_idx + 1))
    [ "$_ff_row_idx" -eq 1 ] && continue
    [ -n "${_ff_key}${_ff_act}${_ff_val}" ] || continue

    _ff_key_re=$(ff_escape_key_re "$_ff_key")
    _ff_count=$(ff_count_key "$_ff_work" "$_ff_key_re") || ff_fail "! Failed verifying key '$_ff_key'" || return 1
    case "$_ff_act" in
      set|add)
        if [ "$_ff_count" -ne 1 ]; then
          ff_fail "! Verification failed: key '$_ff_key' appears $_ff_count times (expected 1)" || return 1
        fi
        _ff_xml_val=$(ff_xml_escape "$_ff_val") || ff_fail "! Verification escape failed for '$_ff_key'" || return 1
        _ff_actual=$(sed -n "s|^[ 	]*<${_ff_key_re}>\([^<]*\)</${_ff_key_re}>[ 	]*$|\1|p" "$_ff_work")
        if [ "$_ff_actual" != "$_ff_xml_val" ]; then
          ff_fail "! Verification failed: key '$_ff_key' value mismatch" || return 1
        fi
        ;;
      remove)
        if [ "$_ff_count" -ne 0 ]; then
          ff_fail "! Verification failed: removed key '$_ff_key' still present ($_ff_count times)" || return 1
        fi
        ;;
    esac
  done < "$_ff_tsv_norm"

  mv -f "$_ff_work" "$_ff_out" || ff_fail "! Failed writing output XML: $_ff_out" || return 1
  ff_cleanup_tmp
  return 0
}
# --- END floating_feature patcher ---

_ff_patch_tsv="$MODPATH/patch/floating_feature.patch.tsv"
if [ ! -f "$_ff_patch_tsv" ] && [ -n "${ZIPFILE:-}" ] && [ -f "$ZIPFILE" ] && command -v unzip >/dev/null 2>&1; then
  mkdir -p "$MODPATH/patch"
  unzip -o "$ZIPFILE" "patch/floating_feature.patch.tsv" -d "$MODPATH" >/dev/null 2>&1 || true
fi
[ -f "$_ff_patch_tsv" ] || abort "! Missing patch/floating_feature.patch.tsv"

ui_print "- Patching /system/etc/floating_feature.xml..."
ff_patch_file "/system/etc/floating_feature.xml" "$_ff_patch_tsv" "$MODPATH/system/etc/floating_feature.xml"
rm -f "$_ff_patch_tsv"
rmdir "$MODPATH/patch" 2>/dev/null || true

# Ensure standard ownership/permissions and SELinux context (F6b) on all module files.
set_perm_recursive "$MODPATH/system" 0 0 0755 0644
set_perm "$MODPATH/action.sh" 0 0 0755
set_perm "$MODPATH/boot-completed.sh" 0 0 0755
set_perm "$MODPATH/uninstall.sh" 0 0 0755
chcon -R u:object_r:system_file:s0 "$MODPATH/system" 2>/dev/null || true
chcon u:object_r:system_file:s0 "$MODPATH/system/etc/floating_feature.xml" 2>/dev/null || true

if [ -d "$MODPATH/system/lib64" ]; then
  chcon -R u:object_r:system_lib_file:s0 "$MODPATH/system/lib64" 2>/dev/null || true
fi

ui_print "- A36 to Flagship (Final Build) installed!"
ui_print "- Reminder (F1): In KernelSU Superuser, turn Umount modules OFF for:"
ui_print "  aicore, hwresourceshare, mediasearch, ssco, interpreter,"
ui_print "  smartsuggestions, photoretouching, visual.cloudcore."
ui_print "- PhotoEditor 3.9.09.16 will auto-install on rooted boot if"
ui_print "  missing/older. OfflineLanguageModel is a separate APK (see README)."
ui_print "- Use the module Action button before planned cold reboots."
