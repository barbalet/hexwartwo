import HexCore
import SwiftUI

@MainActor
struct FrontCommandPanel: View {
  @ObservedObject var s: Session
  @State private var expanded = false

  var body: some View {
    VStack(alignment: .leading, spacing: 10) {
      Text(s.phase).font(.system(size: 25, weight: .bold, design: .serif))
      HStack {
        Text(
          s.result == 0
            ? s.activeName + " orders" : s.result > 0 ? "Allied victory" : "Axis victory"
        )
        .font(.caption.bold()).padding(6).foregroundStyle(Color.paper)
        .background(
          (s.result == 0 ? s.active == 0 : s.result > 0) ? Color.army : .rust,
          in: RoundedRectangle(cornerRadius: 4))
        Spacer()
        Text("Date \((s.turn+1)/2) of \(s.scene.turns/2)").font(.callout.bold())
      }
      Text(s.brief).fixedSize(horizontal: false, vertical: true)
      if s.result == 0 { controls }
      DisclosureGroup(isExpanded: $expanded) {
        Text("Allies need Paris, 14 of 20 cities and 3 in Germany by 8 May 1945.")
          .font(.callout).fixedSize(horizontal: false, vertical: true).padding(.vertical, 4)
        ForEach(s.objectives) { o in
          Button {
            s.jump(o.pos)
          } label: {
            HStack {
              Text(o.name).bold()
              Spacer()
              Text(o.neutral ? "Neutral" : o.lost ? "Axis" : "Allies").foregroundStyle(
                o.neutral ? Color.gray : o.lost ? .rust : .army)
            }.contentShape(Rectangle())
          }.buttonStyle(.plain).padding(.vertical, 2)
        }
      } label: {
        Text("Allied cities  \(s.held)/20   ·   Germany  \(hw_rhine(s.game))/6").font(
          .callout.bold())
      }
    }
  }
  private var controls: some View {
    VStack(alignment: .leading, spacing: 9) {
      HStack(spacing: 8) {
        ForEach(0..<2, id: \.self) { side in
          VStack(alignment: .leading, spacing: 3) {
            Text(side == 0 ? "Allies" : "Axis").bold().foregroundStyle(
              side == 0 ? Color.army : .rust)
            Picker(
              side == 0 ? "Allies" : "Axis",
              selection: Binding(get: { s.controllers[side] }, set: { s.control(side, $0) })
            ) {
              Text("Human").tag(-1)
              Text("Balanced AI").tag(0)
              Text("Hold AI").tag(1)
              Text("No orders").tag(2)
            }.labelsHidden()
            Text(
              "\(hw_strength(s.game,Int32(side))) str · \(hw_reserve(s.game,Int32(side))) reserve"
            ).font(.caption)
          }.frame(maxWidth: .infinity, alignment: .leading)
        }
      }
      HStack {
        let air = hw_air(s.game)
        Text(air == 0 ? "Air · even" : (air > 0 ? "Allied air +" : "Axis air +") + String(abs(air)))
          .font(.callout.bold())
        Spacer()
        Button {
          s.changePlan()
        } label: {
          Label(s.priority == 0 ? "Supplies" : "Air cover", systemImage: "arrow.left.arrow.right")
        }.disabled(s.computer).help("Change priority once per turn")
      }
      if !s.notice.isEmpty { Text(s.notice).font(.caption) }
      HStack {
        Button {
          s.automatic.toggle()
        } label: {
          Label(
            s.automatic ? "Pause" : "Run AI", systemImage: s.automatic ? "pause.fill" : "play.fill")
        }.disabled(!s.computer).buttonStyle(.borderedProminent).tint(
          s.automatic ? Color.rust : .army)
        Button("Step side") { s.advance(auto: true) }.disabled(s.automatic)
        Spacer()
        Button {
          s.fit()
        } label: {
          Image(systemName: "scope")
        }.keyboardShortcut("f", modifiers: [])
      }
      HStack {
        Button("Next phase") { s.simulate(finish: false) }
        Button("To 1945") { s.simulate(finish: true) }
      }.disabled(s.automatic || s.controllers.contains(-1)).help(
        "Set both commands to AI to fast-forward")
    }
  }
}
