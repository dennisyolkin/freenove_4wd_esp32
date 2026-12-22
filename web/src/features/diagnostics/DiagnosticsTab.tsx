import { Card, CardGrid } from '../../components/Card'

/** One card per component of the car, to check that each one works. */
export function DiagnosticsTab() {
  return (
    <CardGrid>
      <Card title="Component tests">
        <p>
          Each part of the car gets a card here to read or drive it: sensors first, then motors,
          servos, lights and sound, then the camera.
        </p>
      </Card>
    </CardGrid>
  )
}
