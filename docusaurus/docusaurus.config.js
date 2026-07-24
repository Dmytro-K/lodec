const {themes: prismThemes} = require('prism-react-renderer');

/** @type {import('@docusaurus/types').Config} */
const config = {
  title: 'lodec',
  tagline: 'A low-complexity, logarithm-based audio codec',
  favicon: 'img/logo.svg',

  url: 'https://dmytro-k.github.io',
  baseUrl: '/',
  organizationName: 'Dmytro-K',
  projectName: 'lodec',

  onBrokenLinks: 'throw',

  presets: [
    [
      'classic',
      {
        blog: false,
        docs: {
          routeBasePath: 'docs',
          sidebarPath: require.resolve('./sidebars.js'),
        },
        theme: {
          customCss: require.resolve('./src/css/custom.css'),
        },
      },
    ],
  ],

  themeConfig: {
    colorMode: {
      respectPrefersColorScheme: true,
    },
    navbar: {
      title: 'lodec',
      logo: {
        alt: 'lodec logo',
        src: 'img/logo.svg',
      },
      items: [
        {
          type: 'docSidebar',
          sidebarId: 'guideSidebar',
          position: 'left',
          label: 'Documentation',
        },
        {
          href: 'https://github.com/Dmytro-K/lodec',
          label: 'GitHub',
          position: 'right',
        },
      ],
    },
    footer: {
      style: 'dark',
      links: [
        {
          title: 'Documentation',
          items: [
            {label: 'Overview', to: '/docs/overview'},
            {label: 'Getting started', to: '/docs/getting-started'},
            {label: 'Packed LNS formats', to: '/docs/concepts/packed-lns'},
          ],
        },
        {
          title: 'Reference',
          items: [
            {label: 'Command line', to: '/docs/reference/cli'},
            {label: 'C API', to: '/docs/reference/c-api'},
          ],
        },
        {
          title: 'Project',
          items: [
            {
              label: 'Source code',
              href: 'https://github.com/Dmytro-K/lodec',
            },
            {
              label: 'Issue tracker',
              href: 'https://github.com/Dmytro-K/lodec/issues',
            },
          ],
        },
      ],
      copyright: `Copyright © ${new Date().getFullYear()} lodec contributors.`,
    },
    prism: {
      theme: prismThemes.github,
      darkTheme: prismThemes.dracula,
      additionalLanguages: ['bash', 'c', 'cmake'],
    },
  },
};

module.exports = config;
