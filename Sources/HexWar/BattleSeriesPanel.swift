import HexCore
import SwiftUI

@MainActor
struct BattleSeriesPanel: View {
  @ObservedObject var s: Session
  private var n: Int32 { s.battle }
  private var size: Int32 { hw_operation_size() }
  private var base: Int32 { n - n % size }
  private var attacker: String { (s.active ^ Int((s.turn - 1) % 2)) == 0 ? "Allies" : "Axis" }

  var body: some View {
    VStack(alignment: .leading, spacing: 10) {
      Text("BATTLE \(n + 1) / \(hw_battles())").font(.caption.bold()).tracking(1)
      Picker("Operation", selection: Binding(get: { base }, set: { s.seekBattle($0, watch: s.automatic) })) {
        ForEach(Array(stride(from: Int32(0), to: hw_battles(), by: Int(size))), id: \.self) { i in
          Text("\(i / size + 1). \(string(hw_operation(i)))").tag(i)
        }
      }.labelsHidden().frame(maxWidth: .infinity)
      Picker("Engagement", selection: Binding(get: { n }, set: { s.seekBattle($0, watch: s.automatic) })) {
        ForEach(base..<(base + size), id: \.self) { i in
          Text("\(i + 1). \(string(hw_location(i))) / \(string(hw_mission(i)))").tag(i)
        }
      }.labelsHidden().frame(maxWidth: .infinity)
      HStack {
        Text(s.result == 0 ? "\(s.activeName) to act" : s.result > 0 ? "Allies won" : "Axis won")
          .font(.headline)
        Spacer()
        Text("Round \((s.turn + 1) / 2) / \(hw_battle_limit(n) / 2)").font(.callout)
      }
      Text("\(attacker) attack. \(string(hw_objective(n)))").fixedSize(horizontal: false, vertical: true)
      HStack {
        Button(s.automatic ? "Pause" : s.atEnd ? "Watch again" : "Watch") {
          if s.atEnd { s.seekBattle(0, watch: true) } else {
            let run = !s.automatic
            s.choose(-1)
            s.formation = -1
            s.automatic = run
          }
        }.buttonStyle(.borderedProminent).tint(s.automatic ? Color.rust : .army)
        Button("Step side") {
          s.automatic = false
          s.advance(auto: true)
        }.disabled(s.result != 0)
        Picker("Speed", selection: $s.secondsPerSide) {
          Text("½×").tag(1.6)
          Text("1×").tag(0.8)
          Text("2×").tag(0.4)
          Text("5×").tag(0.16)
          Text("10×").tag(0.08)
        }.labelsHidden()
      }
      HStack {
        Button("Replay") { s.replayBattle() }
        Button("Next battle →") { s.nextBattle() }.disabled(s.atEnd)
        Spacer()
        Button { s.fit() } label: { Image(systemName: "scope") }.keyboardShortcut("f", modifiers: [])
      }
      HStack {
        ForEach([Int32(0), 1], id: \.self) { side in
          VStack(alignment: .leading) {
            Text(side == 0 ? "Allies" : "Axis").bold()
            Text("\(hw_strength(s.game, side)) strength")
            Text("\(hw_battle_attacks(s.game, side)) attacks · \(hw_battle_wins(s.game, side)) wins").font(.caption)
          }.frame(maxWidth: .infinity, alignment: .leading)
            .foregroundStyle(side == 0 ? Color.army : Color.rust)
        }
      }.padding(8).background(.white.opacity(0.5))
      if s.result != 0 && (n + 1) % size == 0 {
        let diff = hw_battle_wins(s.game, 0) - hw_battle_wins(s.game, 1)
        Text(diff == 0 ? "Campaign drawn" : diff > 0 ? "Allies win campaign" : "Axis win campaign").bold()
      }
      Text("Campaign \(n % size + 1) / \(size) · \(s.living.filter { $0.maximum > 6 }.count) veterans")
        .font(.caption.bold())
      ForEach(s.objectives) { obj in
        Button { s.jump(obj.pos) } label: {
          HStack {
            Text("◆ \(Board.label(obj.pos))")
            Spacer()
            Text(obj.lost ? "Axis" : "Allies").foregroundStyle(obj.lost ? Color.rust : Color.army)
          }
        }.buttonStyle(.plain)
      }
    }
  }
}
