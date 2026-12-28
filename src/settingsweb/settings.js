(() => {
    'use strict';

    const init = window.__SHIRO_INIT__ || {};
    const STRINGS = init.strings || { en: {} };
    const LANGUAGES = Array.isArray(init.languages) ? init.languages : [{ tag: 'en', name: 'English' }];
    const LANG_TAGS = LANGUAGES.map(language => language.tag);
    const plugins = Array.isArray(init.plugins) ? init.plugins : [];
    const fonts = Array.isArray(init.fonts) ? init.fonts : [];
    const themes = Array.isArray(init.themes) ? init.themes : ['Light', 'Dark'];

    const CATEGORIES = [
        { id: 'common', title: 'common', description: 'commonIntro', icon: 'star' },
        { id: 'appearance', title: 'appearance', description: 'appearanceIntro', icon: 'palette' },
        { id: 'launcher', title: 'launcher', description: 'interactionIntro', icon: 'rocket' },
        { id: 'fonts', title: 'fonts', description: 'fontsIntro', icon: 'type' },
        { id: 'plugins', title: 'plugins', description: 'pluginIntro', icon: 'extensions' }
    ];

    const SETTINGS = [
        { id: 'theme', category: 'appearance', home: true, title: 'theme', description: 'themeDetail', control: 'select', options: 'themes', keywords: 'color colours colors theme dark light nord maple atom things github 主题 颜色 配色 深色 浅色' },
        { id: 'language', category: 'appearance', home: true, title: 'languageLabel', description: 'languageDetail', control: 'select', options: 'languages', keywords: 'language locale i18n 语言 語言 言語 언어' },
        { id: 'animations', category: 'appearance', home: true, title: 'animations', description: 'animationsDetail', control: 'checkbox', keywords: 'animation animations motion transition effect 动效 动画 動畫' },
        { id: 'headerProvider', category: 'appearance', title: 'statusDisplay', description: 'statusDetail', control: 'select', options: 'headerProviders', keywords: 'search bar status clock cpu gpu 搜索栏 时钟 性能' },
        { id: 'material', category: 'appearance', home: false, title: 'material', description: 'backdropDetail', control: 'select', options: 'materials', keywords: 'material backdrop mica acrylic solid 材质 背景 透明 云母 亚克力' },
        { id: 'customThemes', category: 'appearance', home: false, title: 'customThemes', description: 'themesDetail', control: 'action', action: 'openThemes', label: 'openFolder', keywords: 'theme folder custom themes ini 主题 文件夹 自定义' },
        { id: 'hotkey', category: 'launcher', home: true, title: 'hotkey', description: 'hotkeyDetail', control: 'hotkey', keywords: 'hotkey shortcut keybinding 快捷键 快速键 热键' },
        { id: 'hideOnBlur', category: 'launcher', home: true, title: 'hideOnBlur', description: 'blurDetail', control: 'checkbox', keywords: 'hide blur focus lose 失去焦点 隐藏' },
        { id: 'startup', category: 'launcher', home: true, title: 'startup', description: 'startupDetail', control: 'checkbox', keywords: 'startup startup autostart sign in login 登录 自启 启动' },
        { id: 'clearOnHide', category: 'launcher', home: false, title: 'clearOnHide', description: 'clearDetail', control: 'checkbox', keywords: 'clear empty reset query 清空 清除' },
        { id: 'showIcons', category: 'launcher', home: false, title: 'showIcons', description: 'iconsDetail', control: 'checkbox', keywords: 'icons favicon app icon 图标 图标' },
        { id: 'uiFontFamily', category: 'fonts', home: true, title: 'uiFont', description: 'uiFontDetail', control: 'font-family', keywords: 'font family typeface interface ui 字体 字型 字体 家庭' },
        { id: 'uiFontSize', category: 'fonts', home: true, title: 'uiFontSize', description: 'uiFontSizeDetail', control: 'number', keywords: 'font size text zoom 字号 字体大小' }
    ];

    const CSS_ICONS = {
        search: '<svg viewBox="0 0 16 16" aria-hidden="true"><circle cx="6.5" cy="6.5" r="4.5" fill="none" stroke="currentColor" stroke-width="1.4"></circle><path d="M10 10l3.5 3.5" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round"></path></svg>',
        check: '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M3.2 8.2l3.1 3.1 6.5-6.8" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"></path></svg>',
        chevron: '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M4 6l4 4 4-4" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round"></path></svg>',
        close: '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M4 4l8 8M12 4l-8 8" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round"></path></svg>',
        star: '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M8 1.8l1.95 3.95 4.35.63-3.15 3.07.74 4.33L8 11.74l-3.89 2.04.74-4.33L1.7 6.38l4.35-.63L8 1.8z" fill="none" stroke="currentColor" stroke-width="1.25" stroke-linejoin="round"></path></svg>',
        palette: '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M8 1.8a6.2 6.2 0 100 12.4c.9 0 1.4-.5 1.4-1.2 0-.5-.2-.8-.2-1.2 0-.7.5-1.2 1.2-1.2h1.1c1.3 0 2.2-.9 2.2-2.2C13.7 4.5 11.1 1.8 8 1.8z" fill="none" stroke="currentColor" stroke-width="1.25"></path><circle cx="5.1" cy="6.2" r="0.8" fill="currentColor"></circle><circle cx="8" cy="4.7" r="0.8" fill="currentColor"></circle><circle cx="10.9" cy="6.2" r="0.8" fill="currentColor"></circle><circle cx="5.4" cy="9.4" r="0.8" fill="currentColor"></circle></svg>',
        rocket: '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M6.2 10.2L3.4 12l.7-2.9C3.4 7.5 4.4 4 7.7 2c1.2 1.2 2 2.7 2.2 4.5 2.1.8 4 2.3 4.6 5-2.5-.1-4.4-.8-5.8-2.1" fill="none" stroke="currentColor" stroke-width="1.25" stroke-linecap="round" stroke-linejoin="round"></path><circle cx="9" cy="5.7" r="1" fill="none" stroke="currentColor" stroke-width="1.1"></circle><path d="M5.4 10.6l1.2 1.2M3.1 13.1c.7-.1 1.4-.4 2-.9" fill="none" stroke="currentColor" stroke-width="1.1" stroke-linecap="round"></path></svg>',
        type: '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M3 3.2h10M8 3.2v9.6M5.2 12.8h5.6" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round"></path></svg>',
        extensions: '<svg viewBox="0 0 16 16" aria-hidden="true"><rect x="2.4" y="2.4" width="4.7" height="4.7" rx="0.7" fill="none" stroke="currentColor" stroke-width="1.25"></rect><rect x="8.9" y="2.4" width="4.7" height="4.7" rx="0.7" fill="none" stroke="currentColor" stroke-width="1.25"></rect><rect x="2.4" y="8.9" width="4.7" height="4.7" rx="0.7" fill="none" stroke="currentColor" stroke-width="1.25"></rect><rect x="8.9" y="8.9" width="4.7" height="4.7" rx="0.7" fill="none" stroke="currentColor" stroke-width="1.25"></rect></svg>',
        apps: '<svg viewBox="0 0 16 16" aria-hidden="true"><rect x="2.2" y="2.2" width="4.8" height="4.8" rx="0.8" fill="none" stroke="currentColor" stroke-width="1.25"></rect><rect x="9" y="2.2" width="4.8" height="4.8" rx="0.8" fill="none" stroke="currentColor" stroke-width="1.25"></rect><rect x="2.2" y="9" width="4.8" height="4.8" rx="0.8" fill="none" stroke="currentColor" stroke-width="1.25"></rect><rect x="9" y="9" width="4.8" height="4.8" rx="0.8" fill="none" stroke="currentColor" stroke-width="1.25"></rect></svg>',
        package: '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M8 1.8l5 2.8v6.8L8 14.2l-5-2.8V4.6L8 1.8z" fill="none" stroke="currentColor" stroke-width="1.25" stroke-linejoin="round"></path><path d="M3.2 4.7L8 7.5l4.8-2.8M8 7.5v6.5" fill="none" stroke="currentColor" stroke-width="1.25" stroke-linejoin="round"></path></svg>',
        folder: '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M1.8 4.2c0-.5.4-.9.9-.9h3l1.4 1.5h5.2c.5 0 .9.4.9.9v5.8c0 .5-.4.9-.9.9H2.7c-.5 0-.9-.4-.9-.9V4.2z" fill="none" stroke="currentColor" stroke-width="1.25" stroke-linejoin="round"></path></svg>',
        globe: '<svg viewBox="0 0 16 16" aria-hidden="true"><circle cx="8" cy="8" r="5.8" fill="none" stroke="currentColor" stroke-width="1.25"></circle><path d="M2.4 8h11.2M8 2.2c1.7 1.6 2.5 3.5 2.5 5.8S9.7 12.2 8 13.8C6.3 12.2 5.5 10.3 5.5 8S6.3 3.8 8 2.2z" fill="none" stroke="currentColor" stroke-width="1.15"></path></svg>',
        translate: '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M2 3.2h4.3M4.15 2v1.2M2.7 6.2c1.1-1.3 1.9-2.7 2.3-4.2M2.4 4.4c.5 1 1.3 1.8 2.4 2.3" fill="none" stroke="currentColor" stroke-width="1.2" stroke-linecap="round"></path><path d="M8.2 9.2h5.1M10.75 7.5v1.7M8 13.3l2.2-5.8 2.2 5.8M8.8 11.6h3" fill="none" stroke="currentColor" stroke-width="1.2" stroke-linecap="round" stroke-linejoin="round"></path></svg>',
        calculator: '<svg viewBox="0 0 16 16" aria-hidden="true"><rect x="3.2" y="1.8" width="9.6" height="12.4" rx="1.2" fill="none" stroke="currentColor" stroke-width="1.25"></rect><rect x="4.6" y="3.2" width="6.8" height="2.2" rx="0.3" fill="none" stroke="currentColor" stroke-width="1.1"></rect><circle cx="5.4" cy="8" r="0.65" fill="currentColor"></circle><circle cx="8" cy="8" r="0.65" fill="currentColor"></circle><circle cx="10.6" cy="8" r="0.65" fill="currentColor"></circle><circle cx="5.4" cy="10.8" r="0.65" fill="currentColor"></circle><circle cx="8" cy="10.8" r="0.65" fill="currentColor"></circle><circle cx="10.6" cy="10.8" r="0.65" fill="currentColor"></circle></svg>',
        plugin: '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M6.2 2.2h3.6v2.1c0 .5-.4.9-.9.9-.4 0-.8.3-.8.8s.4.8.8.8c.5 0 .9.4.9.9v2h-2c-.5 0-.9-.4-.9-.9 0-.4-.3-.8-.8-.8s-.8.4-.8.8c0 .5-.4.9-.9.9h-2V6.2c0-.5.4-.9.9-.9h2c.5 0 .9-.4.9-.9V2.2z" fill="none" stroke="currentColor" stroke-width="1.2" stroke-linejoin="round"></path></svg>',
        controller: '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M3.2 5.2h9.6c1.1 0 1.9.8 2.1 1.9l.4 2.5c.2 1.1-.5 2.1-1.6 2.3-.8.1-1.5-.3-2.1-.9l-.7-.7H4.7l-.7.7c-.6.6-1.3 1-2.1.9-1.1-.2-1.8-1.2-1.6-2.3l.4-2.5C1.3 6 2.1 5.2 3.2 5.2z" fill="none" stroke="currentColor" stroke-width="1.25" stroke-linejoin="round"></path><path d="M5.1 7.4v2.2M4 8.5h2.2" fill="none" stroke="currentColor" stroke-width="1.25" stroke-linecap="round"></path><circle cx="10.5" cy="7.6" r="0.7" fill="currentColor"></circle><circle cx="12" cy="9" r="0.7" fill="currentColor"></circle></svg>',
        wegame: '<svg viewBox="0 0 16 16" aria-hidden="true"><rect x="1.8" y="2.4" width="12.4" height="11.2" rx="2.4" fill="none" stroke="currentColor" stroke-width="1.25"></rect><path d="M4.2 5.2l1.7 5.6L8 7.4l2.1 3.4 1.7-5.6" fill="none" stroke="currentColor" stroke-width="1.25" stroke-linecap="round" stroke-linejoin="round"></path></svg>'
    };

    function svg(name, className) {
        const icon = CSS_ICONS[name] || CSS_ICONS.plugin;
        return className ? icon.replace('<svg ', '<svg class="' + className + '" ') : icon;
    }

    function escapeHtml(value) {
        return String(value == null ? '' : value).replace(/[&<>"']/g, character => ({
            '&': '&amp;',
            '<': '&lt;',
            '>': '&gt;',
            '"': '&quot;',
            "'": '&#39;'
        })[character]);
    }

    function trimPrefix(prefix) {
        return String(prefix == null ? '' : prefix).trim();
    }

    function pluginById(id) {
        return plugins.find(plugin => plugin.id === id) || null;
    }

    function pluginName(plugin) {
        if (!plugin) return '';
        const language = Number(state.language) || 0;
        return (plugin.names && (plugin.names[language] || plugin.names[0])) || plugin.id || '';
    }

    function normalizeKeyword(pluginId, raw) {
        const value = String(raw == null ? '' : raw).trim();
        const plugin = pluginById(pluginId);
        const fallback = plugin ? trimPrefix(plugin.defaultPrefix) : '';
        return !value || value === fallback ? '' : value;
    }

    function normalizeSettings(raw) {
        const value = Object.assign({}, raw || {});
        value.theme = String(value.theme || 'Light');
        value.hideOnBlur = value.hideOnBlur !== false;
        value.clearOnHide = value.clearOnHide !== false;
        value.showIcons = value.showIcons !== false;
        value.hotkeyModifiers = Number(value.hotkeyModifiers) || 1;
        value.hotkeyKey = Number(value.hotkeyKey) || 32;
        value.backdrop = Number(value.backdrop) || 0;
        value.language = Math.max(0, Math.min(LANGUAGES.length - 1, Number(value.language) || 0));
        value.useMyMemory = value.useMyMemory !== false;
        value.animations = value.animations !== false;
        value.headerProvider = String(value.headerProvider ?? '');
        value.uiFontFamily = typeof value.uiFontFamily === 'string' ? value.uiFontFamily : '';
        value.uiFontSize = Math.max(9, Math.min(18, parseInt(value.uiFontSize, 10) || 13));
        value.disabledPlugins = Array.isArray(value.disabledPlugins) ? value.disabledPlugins.slice() : [];
        value.pluginPrefixes = Object.assign({}, value.pluginPrefixes || {});
        value.pluginCredentials = Object.assign({}, value.pluginCredentials || {});
        value.pluginOptions = Object.assign({}, value.pluginOptions || {});
        for (const id of Object.keys(value.pluginOptions)) {
            const source = value.pluginOptions[id];
            if (!source || typeof source !== 'object') {
                delete value.pluginOptions[id];
                continue;
            }
            value.pluginOptions[id] = Object.assign({}, source);
        }
        for (const id of Object.keys(value.pluginPrefixes)) {
            const normalized = normalizeKeyword(id, value.pluginPrefixes[id]);
            if (normalized) value.pluginPrefixes[id] = normalized;
            else delete value.pluginPrefixes[id];
        }
        return value;
    }

    function clone(value) {
        return JSON.parse(JSON.stringify(value));
    }

    let state = normalizeSettings(init.settings || {});
    let startup = !!init.startup;
    let palette = init.palette || {};
    let dark = init.dark !== undefined ? !!init.dark : state.theme === 'Dark';
    let page = Math.max(0, Math.min(CATEGORIES.length - 1, Number(init.page) || 0));
    let query = '';
    let selectedPlugin = plugins.length ? plugins[0].id : null;
    let lastConfirmed = normalizeSettings(clone(state));
    let lastConfirmedStartup = startup;
    let requestCounter = 0;
    const pending = new Map();
    let capturing = null;
    let navSignature = '';
    let toastTimer = 0;

    const searchInput = document.getElementById('search');
    const clearButton = document.getElementById('clear-search');
    const countLabel = document.getElementById('search-count');
    const nav = document.getElementById('nav');
    const main = document.getElementById('main');
    const toast = document.getElementById('toast');
    const fontList = document.getElementById('font-list');

    const VS_DARK = {
        'bg': '#1e1e1e', 'sidebar': '#252526', 'title': '#e7e7e7', 'text': '#cccccc', 'muted': '#9d9d9d',
        'border': '#2b2b2b', 'row-border': '#2e2e2e', 'input-bg': '#3c3c3c', 'input-border': '#3c3c3c',
        'focus': '#007fd4', 'hover': '#2a2d2e', 'selection': '#04395e', 'selected-text': '#ffffff',
        'accent': '#007acc', 'accent-fg': '#ffffff', 'accent-hover': '#1f8ad2', 'button-bg': '#0e639c',
        'button-fg': '#ffffff', 'button-border': '#0e639c', 'button-hover': '#1177bb',
        'button-secondary-bg': '#3a3d41', 'button-secondary-fg': '#f0f0f0', 'button-secondary-border': '#3a3d41',
        'button-secondary-hover': '#45494e', 'link': '#3794ff', 'error': '#f14c4c', 'match-bg': '#613214',
        'scrollbar': '#4f4f4f', 'scrollbar-hover': '#6b6b6b', 'checkbox-bg': '#3c3c3c',
        'checkbox-border': '#6b6b6b', 'checkbox-check': '#ffffff', 'code-bg': '#2d2d2d',
        'preview-bg': '#1e1e1e', 'preview-panel': '#252526', 'plugin-icon-bg': '#233b4d',
        'plugin-icon-fg': '#75beff', 'toast-bg': '#252526', 'toast-fg': '#cccccc', 'toast-border': '#454545',
        'topbar-border': '#2b2b2b'
    };

    const VS_LIGHT = {
        'bg': '#ffffff', 'sidebar': '#f3f3f3', 'title': '#1f1f1f', 'text': '#333333', 'muted': '#717171',
        'border': '#e5e5e5', 'row-border': '#efefef', 'input-bg': '#ffffff', 'input-border': '#cecece',
        'focus': '#0090f1', 'hover': '#f0f0f0', 'selection': '#e8f0fe', 'selected-text': '#1f1f1f',
        'accent': '#007acc', 'accent-fg': '#ffffff', 'accent-hover': '#0062a3', 'button-bg': '#007acc',
        'button-fg': '#ffffff', 'button-border': '#007acc', 'button-hover': '#0062a3',
        'button-secondary-bg': '#f3f3f3', 'button-secondary-fg': '#333333', 'button-secondary-border': '#cecece',
        'button-secondary-hover': '#e5e5e5', 'link': '#006ab1', 'error': '#e51400', 'match-bg': '#ffeeba',
        'scrollbar': '#c1c1c1', 'scrollbar-hover': '#a8a8a8', 'checkbox-bg': '#f3f3f3',
        'checkbox-border': '#919191', 'checkbox-check': '#ffffff', 'code-bg': '#f3f3f3',
        'preview-bg': '#ffffff', 'preview-panel': '#f3f3f3', 'plugin-icon-bg': '#e7f1fb',
        'plugin-icon-fg': '#006ab1', 'toast-bg': '#f3f3f3', 'toast-fg': '#333333', 'toast-border': '#cecece',
        'topbar-border': '#e5e5e5'
    };

    function parseHex(value) {
        const match = /^#?([0-9a-f]{6})$/i.exec(String(value || ''));
        if (!match) return [30, 30, 30];
        const number = parseInt(match[1], 16);
        return [(number >> 16) & 255, (number >> 8) & 255, number & 255];
    }

    function hex(bytes) {
        return '#' + bytes.map(value => Math.max(0, Math.min(255, Math.round(value))).toString(16).padStart(2, '0')).join('');
    }

    function mixHex(first, second, percent) {
        const a = parseHex(first);
        const b = parseHex(second);
        const amount = Math.max(0, Math.min(100, percent)) / 100;
        return hex(a.map((channel, index) => channel * (1 - amount) + b[index] * amount));
    }

    function luminance(value) {
        const [red, green, blue] = parseHex(value).map(channel => {
            const normalized = channel / 255;
            return normalized <= 0.04045 ? normalized / 12.92 : Math.pow((normalized + 0.055) / 1.055, 2.4);
        });
        return 0.2126 * red + 0.7152 * green + 0.0722 * blue;
    }

    function customThemeVars(source) {
        const background = source.background || '#1e1e1e';
        const text = source.text || '#cccccc';
        const accent = source.selectionIndicator || source.accent || '#007acc';
        const input = source.input || mixHex(background, text, 12);
        const line = source.line || mixHex(background, text, 22);
        const selection = source.selection || mixHex(background, accent, 28);
        const selectedText = source.selectedText || text;
        const muted = source.subtitle || mixHex(background, text, 55);
        const isDark = source.dark !== undefined ? !!source.dark : luminance(background) < 0.5;
        const accentText = luminance(accent) > 0.58 ? '#1e1e1e' : '#ffffff';
        const border = source.divider || mixHex(background, text, 18);
        const hover = mixHex(background, text, isDark ? 7 : 5);
        return {
            'bg': background,
            'sidebar': isDark ? mixHex(background, '#000000', 9) : mixHex(background, '#000000', 3),
            'title': text,
            'text': text,
            'muted': muted,
            'border': border,
            'row-border': mixHex(background, text, 12),
            'input-bg': input,
            'input-border': line,
            'focus': accent,
            'hover': hover,
            'selection': selection,
            'selected-text': selectedText,
            'accent': accent,
            'accent-fg': accentText,
            'accent-hover': mixHex(accent, accentText === '#ffffff' ? '#ffffff' : '#000000', 12),
            'button-bg': accent,
            'button-fg': accentText,
            'button-border': accent,
            'button-hover': mixHex(accent, accentText === '#ffffff' ? '#ffffff' : '#000000', 14),
            'button-secondary-bg': mixHex(background, text, 10),
            'button-secondary-fg': text,
            'button-secondary-border': mixHex(background, text, 20),
            'button-secondary-hover': mixHex(background, text, 16),
            'link': accent,
            'error': isDark ? '#f14c4c' : '#e51400',
            'match-bg': isDark ? '#613214' : '#ffeeba',
            'scrollbar': mixHex(background, text, 34),
            'scrollbar-hover': mixHex(background, text, 50),
            'checkbox-bg': input,
            'checkbox-border': mixHex(input, text, 45),
            'checkbox-check': accentText,
            'code-bg': mixHex(background, text, 12),
            'preview-bg': background,
            'preview-panel': mixHex(background, text, 5),
            'plugin-icon-bg': mixHex(background, accent, 24),
            'plugin-icon-fg': accent,
            'toast-bg': isDark ? mixHex(background, text, 8) : mixHex(background, text, 4),
            'toast-fg': text,
            'toast-border': mixHex(background, text, 26),
            'topbar-border': border
        };
    }

    function fontFamilyCss() {
        const family = String(state.uiFontFamily || '').replace(/["\\<>;{}]/g, '').trim();
        const stack = '"Segoe UI Variable Text", "Segoe UI", system-ui, sans-serif';
        return family ? '"' + family + '", ' + stack : stack;
    }

    function applyFont() {
        const root = document.documentElement;
        root.style.setProperty('--ui-font', fontFamilyCss());
        root.style.setProperty('--ui-size', Math.max(9, Math.min(18, Number(state.uiFontSize) || 13)) + 'px');
    }

    function applyTheme() {
        const vars = state.theme === 'Dark' ? VS_DARK :
            state.theme === 'Light' ? VS_LIGHT : customThemeVars(palette);
        dark = state.theme === 'Dark' ? true :
            state.theme === 'Light' ? false : (palette.dark !== undefined ? !!palette.dark : dark);
        const root = document.documentElement;
        for (const key of Object.keys(vars)) root.style.setProperty('--' + key, vars[key]);
        root.dataset.theme = dark ? 'dark' : 'light';
    }

    function applyMotion() {
        const root = document.documentElement;
        const motion = !!state.animations && !window.matchMedia('(prefers-reduced-motion: reduce)').matches;
        root.classList.toggle('motion-on', motion);
        root.classList.toggle('motion-off', !motion);
    }

    function t(key) {
        const tag = LANG_TAGS[state.language] || 'en';
        const localized = STRINGS[tag] && STRINGS[tag][key];
        return localized || STRINGS.en[key] || key;
    }

    function tf(key, value) {
        return t(key).replace('{0}', String(value));
    }

    function showToast(message) {
        if (!message) return;
        toast.textContent = message;
        toast.classList.add('show');
        clearTimeout(toastTimer);
        toastTimer = setTimeout(() => toast.classList.remove('show'), 4500);
    }

    function setError(key, message) {
        const element = document.querySelector('[data-error-for="' + key + '"]');
        if (!element) return;
        element.textContent = message || '';
        element.classList.toggle('visible', !!message);
    }

    function effectiveKeyword(plugin) {
        const custom = String(state.pluginPrefixes[plugin.id] || '').trim();
        return custom || trimPrefix(plugin.defaultPrefix);
    }

    function keywordError(pluginId, rawValue) {
        const plugin = pluginById(pluginId);
        if (!plugin) return '';
        const custom = String(rawValue == null ? '' : rawValue).trim();
        if (custom && !/^(=|[A-Za-z0-9-]{1,16})$/.test(custom)) return t('invalidKeyword');
        const token = custom || trimPrefix(plugin.defaultPrefix);
        if (!token) return '';
        const lower = token.toLowerCase();
        const conflict = plugins.find(other => other.hasSearch && other.id !== pluginId &&
            effectiveKeyword(other).toLowerCase() === lower && effectiveKeyword(other) !== '');
        if (!conflict) return '';
        return t('keywordInUse') + ' · ' + token + ' (' + pluginName(conflict) + ' / ' + pluginName(plugin) + ')';
    }

    function pluginDescription(plugin) {
        const keys = {
            applications: 'pluginAppsDescription',
            'packaged-apps': 'pluginPackagedDescription',
            files: 'pluginFilesDescription',
            web: 'pluginWebDescription',
            translation: 'pluginTranslationDescription',
            calculator: 'pluginCalculatorDescription',
            'header-status': 'headerStatusDescription',
            steam: 'pluginSteamDescription',
            wegame: 'pluginWeGameDescription'
        };
        return t(keys[plugin.id] || 'pluginIntro');
    }

    function pluginIconName(id) {
        switch (id) {
            case 'applications': return 'apps';
            case 'packaged-apps': return 'package';
            case 'files': return 'folder';
            case 'web': return 'globe';
            case 'translation': return 'translate';
            case 'calculator': return 'calculator';
            case 'steam': return 'controller';
            case 'wegame': return 'wegame';
            default: return 'plugin';
        }
    }

    function pluginIconHtml(id, large) {
        return '<span class="plugin-icon' + (large ? ' large' : '') + '">' + svg(pluginIconName(id)) + '</span>';
    }

    function pluginSearchText(plugin) {
        const names = Array.isArray(plugin.names) ? plugin.names.join(' ') : '';
        let terms = [plugin.id, names, plugin.version, plugin.author, 'plugin extension keyword wake 插件 扩展 外挂 唤醒词'].join(' ');
        if (plugin.id === 'translation') terms += ' translation provider mymemory deepseek api key 翻译 翻譯 密钥 金钥';
        if (plugin.id === 'files') terms += ' file search f 文件 檔案 搜索 搜寻';
        if (plugin.id === 'web') terms += ' web website browser 网页 网站';
        if (plugin.id === 'applications') terms += ' apps desktop 应用 程式 launch feedback toast notification 启动 提示';
        if (plugin.id === 'packaged-apps') terms += ' packaged store 打包 商店 launch feedback toast notification 启动 提示';
        if (plugin.id === 'calculator') terms += ' calculator calculate math 计算 算数';
        if (plugin.id === 'steam') terms += ' steam game games library 游戏 遊戲 launch feedback toast notification 启动 提示';
        if (plugin.id === 'wegame') terms += ' wegame tencent game games library 腾讯 游戏 遊戲 launch feedback toast notification 启动 提示';
        return terms.toLowerCase();
    }

    function highlightText(text, value) {
        const source = String(text == null ? '' : text);
        const needle = String(value == null ? '' : value).trim();
        if (!needle) return escapeHtml(source);
        const lowerSource = source.toLowerCase();
        const lowerNeedle = needle.toLowerCase();
        let cursor = 0;
        let result = '';
        while (cursor < source.length) {
            const index = lowerSource.indexOf(lowerNeedle, cursor);
            if (index < 0) {
                result += escapeHtml(source.slice(cursor));
                break;
            }
            result += escapeHtml(source.slice(cursor, index));
            result += '<mark>' + escapeHtml(source.slice(index, index + needle.length)) + '</mark>';
            cursor = index + needle.length;
        }
        return result;
    }

    function formatHotkey(modifiers, key) {
        const parts = [];
        if (modifiers & 2) parts.push('Ctrl');
        if (modifiers & 4) parts.push('Shift');
        if (modifiers & 1) parts.push('Alt');
        parts.push(keyLabel(key));
        return parts.join(' + ');
    }

    function keyLabel(key) {
        const names = {
            8: 'Backspace', 9: 'Tab', 13: 'Enter', 19: 'Pause', 20: 'Caps Lock', 27: 'Esc', 32: t('space'),
            33: 'Page Up', 34: 'Page Down', 35: 'End', 36: 'Home', 37: 'Left', 38: 'Up', 39: 'Right',
            40: 'Down', 44: 'Print Screen', 45: 'Insert', 46: 'Delete', 91: 'Win', 92: 'Win', 93: 'Menu',
            106: 'Num *', 107: 'Num +', 109: 'Num -', 110: 'Num .', 111: 'Num /',
            186: ';', 187: '=', 188: ',', 189: '-', 190: '.', 191: '/', 192: '`', 219: '[', 220: '\\',
            221: ']', 222: "'"
        };
        if (key >= 112 && key <= 123) return 'F' + (key - 111);
        if (key >= 65 && key <= 90) return String.fromCharCode(key);
        if (key >= 48 && key <= 57) return String.fromCharCode(key);
        return names[key] || ('Key ' + key);
    }

    function refreshClearButton() {
        clearButton.hidden = !searchInput.value;
    }

    function renderTopbar() {
        searchInput.placeholder = t('searchSettings');
        searchInput.setAttribute('aria-label', t('searchSettings'));
        clearButton.title = t('clearSearch');
        clearButton.setAttribute('aria-label', t('clearSearch'));
        refreshClearButton();
        if (!query) countLabel.textContent = '';
    }

    function renderNav() {
        const signature = String(state.language) + '|' + CATEGORIES.map(category => category.id).join(',');
        if (navSignature !== signature) {
            nav.innerHTML = '<div class="sidebar-list">' + CATEGORIES.map((category, index) =>
                '<button type="button" class="side-item" data-page="' + index + '">' +
                    svg(category.icon, 'side-icon') + '<span>' + escapeHtml(t(category.title)) + '</span>' +
                '</button>').join('') +
                '</div><div class="sidebar-footer">' + escapeHtml(t('autoSaved')) + '</div>';
            navSignature = signature;
        }
        for (const button of nav.querySelectorAll('.side-item')) {
            button.classList.toggle('active', !query && Number(button.dataset.page) === page);
            button.setAttribute('aria-current', !query && Number(button.dataset.page) === page ? 'page' : 'false');
        }
    }

    function inputMarkup(id, value, placeholder, extra) {
        return '<input class="input" type="text" data-setting="' + id + '" value="' +
            escapeHtml(value || '') + '" placeholder="' + escapeHtml(placeholder || '') + '" ' +
            (extra || '') + ' spellcheck="false" autocomplete="off">';
    }

    function checkboxMarkup(attributes, checked) {
        return '<label class="checkbox"><input type="checkbox" ' + attributes + (checked ? ' checked' : '') +
            ' aria-label="' + escapeHtml(t('pluginEnabled')) + '"><span class="box">' + svg('check') + '</span></label>';
    }

    function controlHtml(setting) {
        switch (setting.control) {
            case 'checkbox': {
                const checked = setting.id === 'startup' ? startup : state[setting.id];
                return '<label class="checkbox"><input type="checkbox" data-setting="' + setting.id + '"' +
                    (checked ? ' checked' : '') + ' aria-label="' + escapeHtml(t(setting.title)) +
                    '"><span class="box">' + svg('check') + '</span></label>';
            }
            case 'hotkey':
                return '<div class="setting-error" data-error-for="hotkey"></div>' +
                    '<div class="hotkey-row"><button class="hotkey-button" type="button" data-hotkey>' +
                    escapeHtml(formatHotkey(state.hotkeyModifiers, state.hotkeyKey)) +
                    '</button><button class="link-button" type="button" data-reset-hotkey>' +
                    escapeHtml(t('resetHotkey')) + '</button></div>';
            case 'font-family':
                return inputMarkup(setting.id, state.uiFontFamily, t('systemDefault'), 'list="font-list"');
            case 'number':
                return '<div class="number-wrap"><input class="input number-input" type="number" min="9" max="18" step="1" data-setting="' +
                    setting.id + '" value="' + escapeHtml(state.uiFontSize) + '" aria-label="' +
                    escapeHtml(t(setting.title)) + '"><span class="unit">px</span></div>';
            case 'action':
                return '<button class="button secondary full" type="button" data-action="' + setting.action + '">' +
                    escapeHtml(t(setting.label)) + '</button>';
            case 'select':
                return '<div class="select-wrap"><select class="select" data-setting="' + setting.id + '" aria-label="' +
                    escapeHtml(t(setting.title)) + '">' + selectOptions(setting,
                        setting.id === 'material' ? state.backdrop : state[setting.id]) + '</select>' +
                    svg('chevron', 'select-arrow') + '</div>';
            default:
                return '';
        }
    }

    function selectOptions(setting, current) {
        if (setting.options === 'headerProviders') {
            const available = plugins.filter(plugin => plugin.hasHeader);
            const active = available.some(plugin => plugin.id === current) ? current : '';
            return '<option value=""' + (!active ? ' selected' : '') + '>' + escapeHtml(t('statusButtons')) + '</option>' +
                available.map(plugin => '<option value="' + escapeHtml(plugin.id) + '"' +
                    (plugin.id === active ? ' selected' : '') + (state.disabledPlugins.includes(plugin.id) ? ' disabled' : '') +
                    '>' + escapeHtml(pluginName(plugin)) + '</option>').join('');
        }
        if (setting.options === 'themes') {
            return themes.map(name => {
                const label = name === 'Light' ? t('light') : name === 'Dark' ? t('dark') : name;
                return '<option value="' + escapeHtml(name) + '"' + (name === current ? ' selected' : '') + '>' +
                    escapeHtml(label) + '</option>';
            }).join('');
        }
        if (setting.options === 'languages') {
            return LANGUAGES.map((language, index) => '<option value="' + index + '"' +
                (index === Number(current) ? ' selected' : '') + '>' + escapeHtml(language.name) + '</option>').join('');
        }
        if (setting.options === 'materials') {
            const labels = [t('solid'), t('mica'), t('acrylic')];
            return labels.map((label, index) => '<option value="' + index + '"' +
                (index === Number(current) ? ' selected' : '') + '>' + escapeHtml(label) + '</option>').join('');
        }
        return '';
    }

    function settingRowHtml(setting, highlight) {
        const title = highlight ? highlightText(t(setting.title), query) : escapeHtml(t(setting.title));
        const description = setting.description ?
            (highlight ? highlightText(t(setting.description), query) : escapeHtml(t(setting.description))) : '';
        const control = controlHtml(setting);
        const controlClass = setting.control === 'checkbox' ? ' checkbox-control' :
            setting.control === 'hotkey' ? ' hotkey-control' : '';
        const error = setting.control === 'hotkey' ? '' : '';
        return '<div class="setting" data-setting-row="' + setting.id + '">' +
            '<div class="setting-copy"><div class="setting-title">' + title + '</div>' +
            (description ? '<div class="setting-description">' + description + '</div>' : '') + error + '</div>' +
            '<div class="setting-control' + controlClass + '">' + control + '</div></div>';
    }

    function fontPreviewHtml() {
        const size = Math.max(9, Math.min(18, Number(state.uiFontSize) || 13));
        return '<div class="preview-card">' +
            '<div class="preview-label">' + escapeHtml(t('fontPreview')) + '</div>' +
            '<div class="preview-text" style="font-size:' + (size + 2) + 'px">' + escapeHtml(t('fontPreviewText')) + '</div>' +
            '<div class="preview-result"><div class="preview-result-icon">S</div>' +
            '<div class="preview-result-copy"><div class="preview-result-title" style="font-size:' + (size + 1) + 'px">ShiroLauncher</div>' +
            '<div class="preview-result-subtitle">' + escapeHtml(t('fontPreviewText')) + '</div></div></div></div>';
    }

    function emptyState(title, description, action) {
        return '<div class="empty-state">' + svg('search') +
            '<div class="empty-title">' + escapeHtml(title) + '</div>' +
            (description ? '<div class="empty-description">' + escapeHtml(description) + '</div>' : '') +
            (action || '') + '</div>';
    }

    function renderSettingsPage(pageIndex, animate) {
        const category = CATEGORIES[pageIndex];
        const items = pageIndex === 0 ? SETTINGS.filter(setting => setting.home) :
            SETTINGS.filter(setting => setting.category === category.id);
        let html = '<div class="page' + (animate ? ' page-enter' : '') + '">' +
            '<div class="page-header"><h1 class="page-title">' + escapeHtml(t(category.title)) + '</h1>' +
            '<p class="page-description">' + escapeHtml(t(category.description)) + '</p></div>' +
            '<div class="settings-list">' + items.map(setting => settingRowHtml(setting, false)).join('') + '</div>';
        if (category.id === 'fonts') html += fontPreviewHtml();
        html += '</div>';
        main.innerHTML = html;
    }

    function matchesSetting(setting, needle) {
        const haystack = [t(setting.title), setting.description ? t(setting.description) : '', setting.keywords].join(' ').toLowerCase();
        return haystack.includes(needle);
    }

    function collectSearchResults() {
        const needle = query.trim().toLowerCase();
        const groups = [];
        for (const category of CATEGORIES) {
            const items = SETTINGS.filter(setting => setting.category === category.id && matchesSetting(setting, needle));
            if (items.length) groups.push({ category, items });
        }
        const matchedPlugins = plugins.filter(plugin => pluginSearchText(plugin).includes(needle));
        return {
            groups,
            plugins: matchedPlugins,
            count: groups.reduce((total, group) => total + group.items.length, 0) + matchedPlugins.length
        };
    }

    function pluginResultHtml(plugin) {
        return '<button type="button" class="plugin-result" data-plugin-open="' + escapeHtml(plugin.id) + '">' +
            pluginIconHtml(plugin.id, false) +
            '<span class="plugin-result-copy"><span class="plugin-name">' + highlightText(pluginName(plugin), query) + '</span>' +
            '<span class="plugin-meta">v' + escapeHtml(plugin.version || '') + ' · ' + escapeHtml(plugin.author || '') + '</span>' +
            '<span class="plugin-result-description">' + highlightText(pluginDescription(plugin), query) + '</span></span></button>';
    }

    function renderSearchPage(results, animate) {
        if (!results.count) {
            main.innerHTML = '<div class="page' + (animate ? ' page-enter' : '') + '">' +
                emptyState(t('noSettingsFound'), '', '<button class="button secondary" type="button" data-clear-search>' +
                    escapeHtml(t('clearSearch')) + '</button>') + '</div>';
            countLabel.textContent = '';
            return;
        }
        let html = '<div class="page' + (animate ? ' page-enter' : '') + '">';
        for (const group of results.groups) {
            html += '<div class="result-category">' + escapeHtml(t(group.category.title)) + '</div>' +
                '<div class="settings-list">' + group.items.map(setting => settingRowHtml(setting, true)).join('') + '</div>';
        }
        if (results.plugins.length) {
            html += '<div class="result-category">' + escapeHtml(t('plugins')) + '</div>' +
                results.plugins.map(pluginResultHtml).join('');
        }
        html += '</div>';
        main.innerHTML = html;
        countLabel.textContent = tf('settingsCount', results.count);
    }

    function pluginEnabled(plugin) {
        return !state.disabledPlugins.includes(plugin.id);
    }

    function pluginKeywordRow(plugin) {
        const defaultValue = trimPrefix(plugin.defaultPrefix);
        const custom = state.pluginPrefixes[plugin.id] || '';
        const placeholder = defaultValue ? (t('defaultKeywordPrefix') + ' ' + defaultValue) : t('noKeyword');
        const help = defaultValue
            ? escapeHtml(t('pluginKeywordHelpDefault')) + ' <code>' + escapeHtml(defaultValue) + '</code>'
            : escapeHtml(t('pluginKeywordHelpNoDefault'));
        return '<div class="setting" data-setting-row="plugin-keyword">' +
            '<div class="setting-copy"><div class="setting-title">' + escapeHtml(t('pluginKeywordTitle')) + '</div>' +
            '<div class="setting-description">' + help + '</div>' +
            '<div class="setting-error" data-error-for="plugin-keyword"></div></div>' +
            '<div class="setting-control"><input class="input" type="text" maxlength="16" data-plugin-keyword="' +
            escapeHtml(plugin.id) + '" value="' + escapeHtml(custom) + '" placeholder="' + escapeHtml(placeholder) +
            '" spellcheck="false" autocomplete="off" aria-label="' + escapeHtml(t('pluginKeywordTitle')) + '"></div></div>';
    }

    function pluginEnabledRow(plugin) {
        const enabled = pluginEnabled(plugin);
        return '<div class="setting" data-setting-row="plugin-enabled">' +
            '<div class="setting-copy"><div class="setting-title">' + escapeHtml(t('pluginEnabled')) + '</div>' +
            '<div class="setting-description">' + escapeHtml(t('pluginEnabledDetail')) + '</div></div>' +
            '<div class="setting-control checkbox-control"><label class="checkbox">' +
            '<input type="checkbox" data-plugin-toggle="' + escapeHtml(plugin.id) + '"' + (enabled ? ' checked' : '') +
            ' aria-label="' + escapeHtml(t('pluginEnabled')) + '"><span class="box">' + svg('check') + '</span></label></div></div>';
    }

    function pluginSupportsLaunchFeedback(plugin) {
        return plugin && (plugin.id === 'applications' || plugin.id === 'packaged-apps' ||
            plugin.id === 'steam' || plugin.id === 'wegame');
    }

    function pluginLaunchFeedbackRow(plugin) {
        const enabled = state.pluginOptions?.[plugin.id]?.launchFeedback !== false;
        return '<div class="setting" data-setting-row="plugin-launch-feedback">' +
            '<div class="setting-copy"><div class="setting-title">' + escapeHtml(t('pluginLaunchFeedback')) + '</div>' +
            '<div class="setting-description">' + escapeHtml(t('pluginLaunchFeedbackDetail')) + '</div></div>' +
            '<div class="setting-control checkbox-control"><label class="checkbox">' +
            '<input type="checkbox" data-plugin-launch-feedback="' + escapeHtml(plugin.id) + '"' + (enabled ? ' checked' : '') +
            ' aria-label="' + escapeHtml(t('pluginLaunchFeedback')) + '"><span class="box">' + svg('check') + '</span></label></div></div>';
    }

    function pluginProviderRow(plugin) {
        const deepSeek = !state.useMyMemory;
        return '<div class="setting" data-setting-row="plugin-provider">' +
            '<div class="setting-copy"><div class="setting-title">' + escapeHtml(t('translationProvider')) + '</div>' +
            '<div class="setting-description">' + escapeHtml(t('translationProviderDetail')) + '</div>' +
            '<div class="setting-error" data-error-for="plugin-provider"></div></div>' +
            '<div class="setting-control"><div class="select-wrap"><select class="select" data-plugin-provider="' +
            escapeHtml(plugin.id) + '" aria-label="' + escapeHtml(t('translationProvider')) + '">' +
            '<option value="0"' + (deepSeek ? '' : ' selected') + '>MyMemory</option>' +
            '<option value="1"' + (deepSeek ? ' selected' : '') + '>DeepSeek</option></select>' +
            svg('chevron', 'select-arrow') + '</div></div></div>';
    }

    function pluginCredentialRow(plugin) {
        const credential = state.pluginCredentials[plugin.id] || '';
        return '<div class="setting" data-setting-row="plugin-credential">' +
            '<div class="setting-copy"><div class="setting-title">' + escapeHtml(t('deepSeekKey')) + '</div>' +
            '<div class="setting-description">' + escapeHtml(t('deepSeekDetail')) + '</div>' +
            '<div class="setting-error" data-error-for="plugin-key"></div></div>' +
            '<div class="setting-control"><input class="input" type="password" data-plugin-key="' +
            escapeHtml(plugin.id) + '" value="' + escapeHtml(credential) + '" placeholder="' +
            escapeHtml(t('apiKeyPlaceholder')) + '" autocomplete="off" spellcheck="false" aria-label="' +
            escapeHtml(t('deepSeekKey')) + '"></div></div>';
    }

    function renderPluginDetail(plugin) {
        if (!plugin) return '';
        let settings = pluginEnabledRow(plugin);
        if (pluginSupportsLaunchFeedback(plugin)) settings += pluginLaunchFeedbackRow(plugin);
        if (plugin.hasSearch) settings += pluginKeywordRow(plugin);
        if (plugin.id === 'header-status' && plugin.hasHeader) settings += headerStatusSettings(plugin);
        if (plugin.id === 'translation') settings += pluginProviderRow(plugin) + pluginCredentialRow(plugin);
        return '<div class="plugin-hero">' + pluginIconHtml(plugin.id, true) +
            '<div class="plugin-hero-copy"><h2>' + escapeHtml(pluginName(plugin)) + '</h2>' +
            '<div class="plugin-meta">v' + escapeHtml(plugin.version || '') + ' · ' + escapeHtml(plugin.author || '') +
            ' · ' + escapeHtml(plugin.date || '') + '</div>' +
            '<p class="plugin-desc">' + escapeHtml(pluginDescription(plugin)) + '</p></div></div>' +
            '<div class="plugin-section-title">' + escapeHtml(t('pluginConfiguration')) + '</div>' +
            '<div class="plugin-section">' + settings + '</div>';
    }

    const headerMetrics = [
        ['cpu', 'metricCpu'], ['cpu-clock', 'metricCpuClock'], ['memory', 'metricMemory'],
        ['gpu', 'metricGpu'], ['gpu-temp', 'metricGpuTemp'], ['gpu-clock', 'metricGpuClock'],
        ['vram', 'metricVram'], ['vram-clock', 'metricVramClock'], ['gpu-fan', 'metricGpuFan'],
        ['disk', 'metricDisk'], ['network', 'metricNetwork'], ['battery', 'metricBattery']
    ];

    function headerMetric(options, slot) {
        if (slot === 'row2' && options['row2-none']) return 'none';
        const chosen = headerMetrics.find(([id]) => options[slot + '-' + id]);
        if (chosen) return chosen[0];
        return slot === 'row1' ? 'cpu' : 'gpu';
    }

    function headerStatusSettings(plugin) {
        const options = state.pluginOptions[plugin.id] || {};
        const performance = options.performance === true;
        const select = (key, label, values, selected) => '<div class="select-wrap"><select class="select" data-header-option="' +
            key + '" aria-label="' + escapeHtml(t(label)) + '">' + values.map(([value, title]) =>
                '<option value="' + value + '"' + (value === selected ? ' selected' : '') + '>' +
                escapeHtml(t(title)) + '</option>').join('') + '</select>' + svg('chevron', 'select-arrow') + '</div>';
        const row = (key, control, description) => '<div class="setting"><div class="setting-copy"><div class="setting-title">' +
            escapeHtml(t(key)) + '</div>' + (description ? '<div class="setting-description">' + escapeHtml(t(description)) +
            '</div>' : '') + '</div><div class="setting-control">' + control + '</div></div>';
        const mode = row('headerStatusMode', select('performance', 'headerStatusMode',
            [['0', 'statusClock'], ['1', 'statusPerformance']], performance ? '1' : '0'));
        const clockOptions = [['clock24Hour', true], ['clockSeconds', false], ['clockYear', false],
            ['clockMonth', true], ['clockDay', true], ['clockWeekday', true]];
        const primary = headerMetric(options, 'row1');
        const secondary = headerMetric(options, 'row2');
        const metricRows = performance ? row('primaryMetric', select('row1', 'primaryMetric', headerMetrics, primary)) +
            row('secondaryMetric', select('row2', 'secondaryMetric', [...headerMetrics, ['none', 'metricNone']], secondary)) : '';
        const fields = performance ? [['meters', true], ['background', true, 'backgroundDetail']] : clockOptions;
        if (performance && [primary, secondary].includes('gpu')) fields.unshift(['gpuTemperature', false]);
        return mode + metricRows + fields.map(([key, fallback, description]) => row(key,
            '<label class="checkbox"><input type="checkbox" data-header-option="' + key + '" aria-label="' +
            escapeHtml(t(key)) + '"' + ((options[key] ?? fallback) ? ' checked' : '') +
            '><span class="box">' + svg('check') + '</span></label>', description)).join('');
    }

    function renderPluginsPage(animate) {
        if (!plugins.length) {
            main.innerHTML = '<div class="plugins-page' + (animate ? ' page-enter' : '') + '">' +
                emptyState(t('noPlugins'), '') + '</div>';
            return;
        }
        if (!selectedPlugin || !pluginById(selectedPlugin)) selectedPlugin = plugins[0].id;
        const selected = pluginById(selectedPlugin);
        const item = plugin => {
            const enabled = pluginEnabled(plugin);
            return '<button type="button" class="plugin-item' + (plugin.id === selectedPlugin ? ' selected' : '') +
                '" data-plugin-select="' + escapeHtml(plugin.id) + '" role="option" aria-selected="' +
                (plugin.id === selectedPlugin ? 'true' : 'false') + '">' + pluginIconHtml(plugin.id, false) +
                '<span class="plugin-info"><span class="plugin-name">' + escapeHtml(pluginName(plugin)) + '</span>' +
                '<span class="plugin-description">' + escapeHtml(pluginDescription(plugin)) + '</span>' +
                '<span class="plugin-meta">v' + escapeHtml(plugin.version || '') + ' · ' + escapeHtml(plugin.author || '') + '</span></span>' +
                (enabled ? '' : '<span class="plugin-badge">' + escapeHtml(t('pluginOff')) + '</span>') + '</button>';
        };
        const groups = [
            ['launch', 'pluginCategoryLaunch'], ['tools', 'pluginCategoryTools'],
            ['web', 'pluginCategoryWeb'], ['interface', 'pluginCategoryInterface'], ['other', 'pluginCategoryOther']
        ];
        const items = groups.map(([category, key]) => {
            const entries = plugins.filter(plugin => (plugin.category || 'other') === category);
            if (!entries.length) return '';
            return '<div role="group" aria-labelledby="plugin-category-' + category + '">' +
                '<div class="plugin-category" id="plugin-category-' + category + '">' + escapeHtml(t(key)) +
                '</div>' + entries.map(item).join('') + '</div>';
        }).join('');
        main.innerHTML = '<div class="plugins-page' + (animate ? ' page-enter' : '') + '">' +
            '<div class="plugins-header"><h1 class="page-title">' + escapeHtml(t('plugins')) + '</h1>' +
            '<p class="page-description">' + escapeHtml(t('pluginIntro')) + '</p></div>' +
            '<div class="extensions-layout"><div class="plugin-list-pane">' +
            '<div class="plugin-list-head"><span>' + escapeHtml(t('pluginInstalled')) + '</span><span>' +
            plugins.length + '</span></div><div class="plugin-list" role="listbox" aria-label="' +
            escapeHtml(t('plugins')) + '">' + items + '</div></div>' +
            '<div class="plugin-detail-pane" data-plugin-detail>' + renderPluginDetail(selected) + '</div></div></div>';
    }

    function render(animate) {
        document.documentElement.lang = LANG_TAGS[state.language] || 'en';
        document.title = t('settings');
        applyTheme();
        applyFont();
        applyMotion();
        renderTopbar();
        renderNav();
        main.classList.toggle('plugins-mode', !query && page === 4);
        if (query) {
            const results = collectSearchResults();
            renderSearchPage(results, !!animate);
        } else {
            countLabel.textContent = '';
            if (page === 4) renderPluginsPage(!!animate);
            else renderSettingsPage(page, !!animate);
        }
    }

    function focusSearch() {
        searchInput.focus();
        searchInput.select();
    }

    function clearSearch() {
        searchInput.value = '';
        query = '';
        render(false);
        focusSearch();
    }

    function setPage(index) {
        if (!Number.isInteger(index) || index < 0 || index >= CATEGORIES.length) return;
        page = index;
        query = '';
        searchInput.value = '';
        render(true);
    }

    function publicSettings() {
        const prefixes = {};
        for (const [id, raw] of Object.entries(state.pluginPrefixes || {})) {
            const value = normalizeKeyword(id, raw);
            if (value) prefixes[id] = value;
        }
        const credentials = {};
        for (const [id, value] of Object.entries(state.pluginCredentials || {})) {
            if (value !== undefined && value !== null && String(value).length) credentials[id] = String(value);
        }
        const options = {};
        for (const [id, values] of Object.entries(state.pluginOptions || {})) {
            if (!values || typeof values !== 'object') continue;
            const selected = {};
            for (const [key, value] of Object.entries(values)) {
                if (typeof value === 'boolean') selected[key] = value;
            }
            if (Object.keys(selected).length) options[id] = selected;
        }
        return {
            theme: state.theme,
            hideOnBlur: !!state.hideOnBlur,
            clearOnHide: !!state.clearOnHide,
            showIcons: !!state.showIcons,
            hotkeyModifiers: Number(state.hotkeyModifiers) || 1,
            hotkeyKey: Number(state.hotkeyKey) || 32,
            backdrop: Number(state.backdrop) || 0,
            language: Number(state.language) || 0,
            useMyMemory: !!state.useMyMemory,
            disabledPlugins: (state.disabledPlugins || []).slice(),
            pluginPrefixes: prefixes,
            pluginCredentials: credentials,
            pluginOptions: options,
            animations: !!state.animations,
            headerProvider: state.headerProvider,
            uiFontFamily: String(state.uiFontFamily || ''),
            uiFontSize: Math.max(9, Math.min(18, Number(state.uiFontSize) || 13))
        };
    }

    function requestApply() {
        if (!window.chrome || !window.chrome.webview) return;
        const requestId = ++requestCounter;
        const snapshot = normalizeSettings(clone(state));
        pending.set(requestId, {
            previous: normalizeSettings(clone(lastConfirmed)),
            previousStartup: lastConfirmedStartup,
            snapshot: snapshot,
            snapshotStartup: startup
        });
        window.chrome.webview.postMessage({
            type: 'change',
            requestId: requestId,
            settings: publicSettings(),
            startup: startup
        });
    }

    function onApplied(message) {
        const request = pending.get(message.requestId);
        pending.delete(message.requestId);
        if (!message.ok) {
            if (request) {
                state = normalizeSettings(clone(request.previous));
                startup = request.previousStartup;
                lastConfirmed = normalizeSettings(clone(request.previous));
                lastConfirmedStartup = request.previousStartup;
            }
            render(false);
            showToast(message.error || t('saveFailed'));
            return;
        }
        if (request) {
            lastConfirmed = normalizeSettings(clone(request.snapshot));
            lastConfirmedStartup = request.snapshotStartup;
        }
        if (message.palette) {
            palette = message.palette;
            if (message.dark !== undefined) dark = !!message.dark;
        }
        let startupChanged = false;
        if (typeof message.startup === 'boolean') {
            lastConfirmedStartup = message.startup;
            if (startup !== message.startup) {
                startup = message.startup;
                startupChanged = true;
            }
        }
        applyTheme();
        applyFont();
        applyMotion();
        if (startupChanged) render(false);
        if (message.warning) showToast(message.warning);
    }

    function onHostMessage(event) {
        const message = event.data;
        if (!message || typeof message !== 'object') return;
        if (message.type === 'navigate') {
            const index = Number(message.page);
            if (Number.isInteger(index) && index >= 0 && index < CATEGORIES.length) {
                page = index;
                query = '';
                searchInput.value = '';
                render(true);
                focusSearch();
            }
        } else if (message.type === 'applied') {
            onApplied(message);
        } else if (message.type === 'sync') {
            const previousLanguage = state.language;
            if (message.settings) {
                state = normalizeSettings(message.settings);
                lastConfirmed = normalizeSettings(clone(state));
            }
            if (message.palette) palette = message.palette;
            if (message.dark !== undefined) dark = !!message.dark;
            if (typeof message.startup === 'boolean') {
                startup = message.startup;
                lastConfirmedStartup = startup;
            }
            if (state.language !== previousLanguage) {
                render(false);
            } else {
                applyTheme();
                applyFont();
                applyMotion();
                const themeSelect = document.querySelector('[data-setting="theme"]');
                if (themeSelect) themeSelect.value = state.theme;
                const animationToggle = document.querySelector('[data-setting="animations"]');
                if (animationToggle) animationToggle.checked = state.animations;
                const startupToggle = document.querySelector('[data-setting="startup"]');
                if (startupToggle) startupToggle.checked = startup;
            }
        } else if (message.type === 'focusSearch') {
            focusSearch();
        } else if (message.type === 'toast') {
            showToast(message.text);
        }
    }

    function beginHotkeyCapture(button) {
        if (capturing && capturing.button) {
            capturing.button.classList.remove('capturing');
            capturing.button.textContent = formatHotkey(state.hotkeyModifiers, state.hotkeyKey);
        }
        capturing = { button: button, original: button.textContent };
        button.classList.add('capturing');
        button.textContent = t('pressHotkey');
        setError('hotkey', '');
        button.focus();
    }

    function endHotkeyCapture() {
        if (!capturing) return;
        const { button } = capturing;
        capturing = null;
        button.classList.remove('capturing');
        button.textContent = formatHotkey(state.hotkeyModifiers, state.hotkeyKey);
    }

    function handleHotkeyEvent(event) {
        if (!capturing) return false;
        if (event.key === 'Escape') {
            endHotkeyCapture();
            event.preventDefault();
            event.stopPropagation();
            return true;
        }
        if (['Control', 'Alt', 'Shift', 'Meta'].includes(event.key)) {
            event.preventDefault();
            event.stopPropagation();
            return true;
        }
        const modifiers = (event.altKey ? 1 : 0) | (event.ctrlKey ? 2 : 0) | (event.shiftKey ? 4 : 0);
        const key = event.keyCode || 0;
        if (!modifiers || !key || key === 123) {
            setError('hotkey', t('invalidHotkey'));
            event.preventDefault();
            event.stopPropagation();
            return true;
        }
        state.hotkeyModifiers = modifiers;
        state.hotkeyKey = key;
        endHotkeyCapture();
        setError('hotkey', '');
        requestApply();
        event.preventDefault();
        event.stopPropagation();
        return true;
    }

    function handleInput(event) {
        const target = event.target;
        if (!(target instanceof HTMLElement)) return;
        if (target === searchInput) {
            query = target.value.trim();
            render(false);
            return;
        }
        if (target.dataset.setting === 'uiFontFamily') {
            state.uiFontFamily = target.value;
            applyFont();
            return;
        }
        if (target.dataset.setting === 'uiFontSize') {
            const value = parseInt(target.value, 10);
            if (Number.isFinite(value) && value >= 9 && value <= 18) {
                state.uiFontSize = value;
                applyFont();
            }
            return;
        }
        if (target.dataset.pluginKey !== undefined) {
            state.pluginCredentials[target.dataset.pluginKey] = target.value;
            return;
        }
    }

    function handleSettingChange(target) {
        const key = target.dataset.setting;
        if (target.type === 'checkbox') {
            if (key === 'startup') startup = target.checked;
            else state[key] = target.checked;
            if (key === 'animations') applyMotion();
            requestApply();
            return;
        }
        if (target.tagName === 'SELECT') {
            if (key === 'headerProvider') {
                state.headerProvider = target.value;
                requestApply();
                return;
            }
            if (key === 'language') {
                const index = parseInt(target.value, 10);
                if (Number.isFinite(index) && index >= 0 && index < LANGUAGES.length) {
                    state.language = index;
                    render(true);
                    requestApply();
                }
                return;
            }
            if (key === 'theme') {
                state.theme = target.value;
                requestApply();
                return;
            }
            if (key === 'material') {
                state.backdrop = parseInt(target.value, 10) || 0;
                requestApply();
                return;
            }
            return;
        }
        if (key === 'uiFontFamily') {
            state.uiFontFamily = target.value.trim();
            if (target.value !== state.uiFontFamily) target.value = state.uiFontFamily;
            applyFont();
            requestApply();
            return;
        }
        if (key === 'uiFontSize') {
            const value = Math.max(9, Math.min(18, parseInt(target.value, 10) || 13));
            state.uiFontSize = value;
            target.value = String(value);
            applyFont();
            requestApply();
        }
    }

    function handlePluginChange(target) {
        if (target.dataset.headerOption !== undefined) {
            const key = target.dataset.headerOption;
            const options = state.pluginOptions['header-status'] ||= {};
            const metric = key === 'row1' || key === 'row2';
            if (metric) {
                for (const old of Object.keys(options)) if (old.startsWith(key + '-')) delete options[old];
                options[key + '-' + target.value] = true;
            } else options[key] = key === 'performance' ? target.value === '1' : target.checked;
            requestApply();
            if (key === 'performance' || metric) {
                render(false);
                main.querySelector('[data-header-option="' + key + '"]')?.focus({ preventScroll: true });
            }
            return;
        }
        if (target.dataset.pluginToggle !== undefined) {
            const id = target.dataset.pluginToggle;
            if (target.checked) state.disabledPlugins = state.disabledPlugins.filter(value => value !== id);
            else if (!state.disabledPlugins.includes(id)) state.disabledPlugins.push(id);
            requestApply();
            render(false);
            return;
        }
        if (target.dataset.pluginLaunchFeedback !== undefined) {
            const id = target.dataset.pluginLaunchFeedback;
            state.pluginOptions = state.pluginOptions || {};
            state.pluginOptions[id] = state.pluginOptions[id] || {};
            state.pluginOptions[id].launchFeedback = target.checked;
            requestApply();
            return;
        }
        if (target.dataset.pluginProvider !== undefined) {
            const plugin = pluginById(target.dataset.pluginProvider);
            if (!plugin) return;
            const deepSeek = target.value === '1';
            if (deepSeek && !String(state.pluginCredentials[plugin.id] || '').trim()) {
                target.value = state.useMyMemory ? '0' : '1';
                setError('plugin-provider', t('enterTranslationKey'));
                return;
            }
            setError('plugin-provider', '');
            state.useMyMemory = !deepSeek;
            requestApply();
            return;
        }
        if (target.dataset.pluginKeyword !== undefined) {
            const id = target.dataset.pluginKeyword;
            const error = keywordError(id, target.value);
            if (error) {
                setError('plugin-keyword', error);
                target.value = state.pluginPrefixes[id] || '';
                return;
            }
            setError('plugin-keyword', '');
            const value = normalizeKeyword(id, target.value);
            if (value) state.pluginPrefixes[id] = value;
            else delete state.pluginPrefixes[id];
            target.value = value;
            requestApply();
            return;
        }
        if (target.dataset.pluginKey !== undefined) {
            const id = target.dataset.pluginKey;
            const value = target.value.trim();
            target.value = value;
            if (value) state.pluginCredentials[id] = value;
            else delete state.pluginCredentials[id];
            setError('plugin-key', '');
            if (!value && !state.useMyMemory) {
                state.useMyMemory = true;
                const provider = document.querySelector('[data-plugin-provider="' + id + '"]');
                if (provider) provider.value = '0';
            }
            requestApply();
        }
    }

    document.addEventListener('click', event => {
        const target = event.target instanceof Element ? event.target.closest(
            '[data-page],[data-plugin-select],[data-plugin-open],[data-hotkey],[data-reset-hotkey],[data-action],#clear-search,[data-clear-search]') : null;
        if (!target) return;
        if (target.id === 'clear-search' || target.hasAttribute('data-clear-search')) {
            clearSearch();
            return;
        }
        if (target.hasAttribute('data-page')) {
            setPage(parseInt(target.dataset.page, 10));
            return;
        }
        if (target.hasAttribute('data-plugin-select')) {
            selectedPlugin = target.dataset.pluginSelect;
            render(true);
            return;
        }
        if (target.hasAttribute('data-plugin-open')) {
            selectedPlugin = target.dataset.pluginOpen;
            page = 4;
            query = '';
            searchInput.value = '';
            render(true);
            return;
        }
        if (target.hasAttribute('data-hotkey')) {
            beginHotkeyCapture(target);
            return;
        }
        if (target.hasAttribute('data-reset-hotkey')) {
            endHotkeyCapture();
            state.hotkeyModifiers = 1;
            state.hotkeyKey = 32;
            setError('hotkey', '');
            const button = document.querySelector('[data-hotkey]');
            if (button) button.textContent = formatHotkey(state.hotkeyModifiers, state.hotkeyKey);
            requestApply();
            return;
        }
        if (target.dataset.action === 'openThemes') {
            if (window.chrome && window.chrome.webview) {
                window.chrome.webview.postMessage({ type: 'openFolder', kind: 'themes' });
            }
        }
    });

    document.addEventListener('change', event => {
        const target = event.target;
        if (!(target instanceof HTMLElement)) return;
        if (target.dataset.setting !== undefined) {
            handleSettingChange(target);
            return;
        }
        if (target.dataset.pluginToggle !== undefined || target.dataset.pluginLaunchFeedback !== undefined ||
            target.dataset.pluginProvider !== undefined || target.dataset.pluginKeyword !== undefined ||
            target.dataset.pluginKey !== undefined || target.dataset.headerOption !== undefined) {
            handlePluginChange(target);
        }
    });

    document.addEventListener('input', handleInput);

    document.addEventListener('keydown', event => {
        if (handleHotkeyEvent(event)) return;
        if ((event.ctrlKey || event.metaKey) && event.key.toLowerCase() === 'f') {
            event.preventDefault();
            focusSearch();
            return;
        }
        if (event.key === 'Escape' && document.activeElement === searchInput && searchInput.value) {
            event.preventDefault();
            clearSearch();
            return;
        }
        if (event.key === 'Enter' && event.target instanceof HTMLElement &&
            (event.target.dataset.pluginKeyword !== undefined || event.target.dataset.pluginKey !== undefined ||
                event.target.dataset.setting === 'uiFontFamily' || event.target.dataset.setting === 'uiFontSize')) {
            event.preventDefault();
            event.target.blur();
        }
    }, true);

    clearButton.addEventListener('click', clearSearch);

    if (window.chrome && window.chrome.webview) {
        window.chrome.webview.addEventListener('message', onHostMessage);
    }

    if (fontList) {
        const fragment = document.createDocumentFragment();
        for (const font of fonts) {
            const option = document.createElement('option');
            option.value = font;
            fragment.appendChild(option);
        }
        fontList.appendChild(fragment);
    }

    render(false);
    requestAnimationFrame(() => {
        document.documentElement.classList.add('ready');
        focusSearch();
    });
})();
