/** @type {import('@docusaurus/plugin-content-docs').SidebarsConfig} */
const sidebars = {
  guideSidebar: [
    'overview',
    'getting-started',
    {
      type: 'category',
      label: 'Concepts',
      items: ['concepts/packed-lns', 'concepts/current-pipeline'],
    },
    {
      type: 'category',
      label: 'Reference',
      items: ['reference/cli', 'reference/c-api'],
    },
    'contributing-docs',
  ],
};

module.exports = sidebars;
