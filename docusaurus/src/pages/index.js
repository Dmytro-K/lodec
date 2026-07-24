import clsx from 'clsx';
import Heading from '@theme/Heading';
import Layout from '@theme/Layout';
import Link from '@docusaurus/Link';
import styles from './index.module.css';

const features = [
  {
    eyebrow: 'Compact representation',
    title: 'Logarithmic samples',
    description:
      'Build 8-bit and 16-bit sign-and-exponent representations together, then select one for each run.',
  },
  {
    eyebrow: 'Predictable hot path',
    title: 'Lookup-table conversion',
    description:
      'Generate conversion tables during initialization, then keep per-sample encode and decode paths compact.',
  },
  {
    eyebrow: 'Portable bytes',
    title: 'Explicit serialization',
    description:
      'Store packed samples in canonical little-endian order instead of depending on host byte order.',
  },
];

function Feature({eyebrow, title, description}) {
  return (
    <article className={styles.feature}>
      <span>{eyebrow}</span>
      <Heading as="h2">{title}</Heading>
      <p>{description}</p>
    </article>
  );
}

export default function Home() {
  return (
    <Layout
      title="Low-complexity logarithmic audio codec"
      description="Documentation for the experimental lodec audio codec">
      <main>
        <header className={styles.hero}>
          <div className={styles.heroInner}>
            <div className={styles.copy}>
              <p className={styles.kicker}>Experimental audio codec · C23</p>
              <Heading as="h1">
                Audio samples,
                <br />
                viewed logarithmically.
              </Heading>
              <p className={styles.lead}>
                lodec is an early prototype exploring low-complexity conversion
                between signed 16-bit PCM and packed logarithmic samples.
              </p>
              <div className={styles.actions}>
                <Link
                  className={clsx('button button--primary button--lg', styles.primaryAction)}
                  to="/docs/getting-started">
                  Get started
                </Link>
                <Link
                  className={clsx('button button--secondary button--lg', styles.secondaryAction)}
                  to="/docs/overview">
                  Read the overview
                </Link>
              </div>
            </div>
            <div className={styles.signal} aria-hidden="true">
              <div className={styles.signalLabel}>PCM → LNS → PCM</div>
              <svg viewBox="0 0 560 240">
                <path
                  className={styles.grid}
                  d="M0 40H560M0 80H560M0 120H560M0 160H560M0 200H560"
                />
                <path
                  className={styles.wave}
                  d="M0 120 C25 120 25 44 50 44 S75 196 100 196 125 70 150 70 175 166 200 166 225 92 250 92 275 146 300 146 325 104 350 104 375 136 400 136 425 112 450 112 475 130 500 130 525 118 560 118"
                />
                <path
                  className={styles.axis}
                  d="M0 120H560"
                />
              </svg>
              <div className={styles.signalMeta}>
                <span>signed PCM16</span>
                <span>little-endian packed samples</span>
              </div>
            </div>
          </div>
        </header>

        <section className={styles.features}>
          <div className={styles.sectionIntro}>
            <p className={styles.kicker}>What exists today</p>
            <Heading as="h2">A focused conversion prototype</Heading>
            <p>
              The project does not yet define a complete audio bitstream or a
              production encoder and decoder. The current implementation is a
              small foundation for evaluating logarithmic sample formats.
            </p>
          </div>
          <div className={styles.featureGrid}>
            {features.map((feature) => (
              <Feature key={feature.title} {...feature} />
            ))}
          </div>
        </section>

        <section className={styles.callout}>
          <div>
            <p className={styles.kicker}>Choose your format</p>
            <Heading as="h2">LNS8 and LNS16. One runtime-selectable binary.</Heading>
          </div>
          <Link className="button button--outline button--lg" to="/docs/concepts/packed-lns">
            Compare formats
          </Link>
        </section>
      </main>
    </Layout>
  );
}
