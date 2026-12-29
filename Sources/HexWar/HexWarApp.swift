import HexCore
import MetalKit
import SwiftUI

@main
struct HexWarApp: App {
  private let renderer: TerrainRenderer?
  private let error: String
  init() {
    do {
      if let device = MTLCreateSystemDefaultDevice() {
        renderer = try TerrainRenderer(device: device)
        error = ""
      } else {
        renderer = nil
        error = "Metal is unavailable on this computer."
      }
    } catch {
      renderer = nil
      self.error = error.localizedDescription
    }
  }
  var body: some Scene {
    Window("Hex War II", id: "operations") {
      if let renderer {
        OperationsView(renderer: renderer)
      } else {
        Text(error).padding()
      }
    }
    .windowStyle(.hiddenTitleBar)
    .defaultSize(width: 1380, height: 900)
  }
}

@MainActor
struct OperationsView: View {
  @StateObject private var s = Session()
  @State private var query = ""
  @State private var restarting = false
  @State private var manual = false
  let renderer: TerrainRenderer
  private var matches: [Town] {
    let q = query.trimmingCharacters(in: .whitespaces)
    if q.isEmpty { return [] }
    return Array(
      Board.towns.filter { $0.name.localizedStandardContains(q) }
        .sorted {
          ($0.name.lowercased().hasPrefix(q.lowercased()) ? 0 : 1, $0.name) < (
            $1.name.lowercased().hasPrefix(q.lowercased()) ? 0 : 1, $1.name
          )
        }.prefix(6))
  }
  private func go(_ t: Town) {
    query = ""
    s.jump(t.id)
  }
  var body: some View {
    VStack(spacing: 0) {
      HStack(spacing: 13) {
        Image(systemName: "hexagon").font(.title2).foregroundStyle(Color.brass)
        Text("Hex War II").font(.system(size: 23, weight: .bold, design: .serif))
        Divider().frame(height: 23)
        Text("WESTERN THEATRE").font(.system(size: 11, weight: .bold)).tracking(2).foregroundStyle(
          Color.brass)
        Spacer()
        if !s.scene.series {
          Button("▶  Watch battles") { s.start(-1) }.buttonStyle(.plain).foregroundStyle(Color.brass)
        }
        HStack {
          Image(systemName: "magnifyingglass")
          TextField("Find a city", text: $query).textFieldStyle(.plain)
            .onSubmit { if let t = matches.first { go(t) } }
          if !query.isEmpty {
            Button {
              query = ""
            } label: {
              Image(systemName: "xmark.circle.fill")
            }.buttonStyle(.plain)
          }
        }.padding(8).frame(width: 224).background(
          Color.paper, in: RoundedRectangle(cornerRadius: 6)
        ).foregroundStyle(Color.ink)
        Button {
          s.automatic = false
          manual = true
        } label: {
          Label("Field manual", systemImage: "book")
        }.buttonStyle(.plain)
      }.padding(.leading, 82).padding(.trailing, 18).frame(height: 61).foregroundStyle(Color.paper)
        .background(Color.ink)
      Color.brass.frame(height: 2)
      HStack(spacing: 0) {
        ScrollView {
          VStack(alignment: .leading, spacing: 13) {
            caption("Campaign")
            Picker("Campaign", selection: Binding(get: { s.scene.id }, set: { s.start($0) })) {
              ForEach(Scenario.all) { sc in Text(sc.title).tag(sc.id) }
            }.labelsHidden().pickerStyle(.menu).frame(maxWidth: .infinity)
            Text(s.date.uppercased()).font(.caption.bold()).tracking(1.3).foregroundStyle(
              Color.rust)
            if s.scene.series {
              BattleSeriesPanel(s: s)
            } else if s.scene.west {
              FrontCommandPanel(s: s)
            } else {
              Text(s.scene.title).font(.system(size: 26, weight: .bold, design: .serif))
              HStack {
                Text("TURN  \(s.turn) / \(s.scene.turns)").font(.caption.bold()).padding(6)
                  .foregroundStyle(Color.paper).background(
                    Color.ink, in: RoundedRectangle(cornerRadius: 4))
                Spacer()
                Text("\(s.held) of \(s.objectives.count) " + (s.scene.sea ? "arrived" : "held"))
                  .bold().foregroundStyle(Color.rust)
              }
              if s.result != 0 {
                Text(s.result > 0 ? "Victory" : "Defeat").font(.title.bold()).foregroundStyle(
                  s.result > 0 ? Color.army : .rust)
              } else {
                Text(
                  s.scene.sea
                    ? "Send one regiment per day to a free British port. All three must arrive by day ten."
                    : "Command \(s.scene.side) in blue. Hold \(s.scene.required) of \(s.objectives.count) objectives against \(s.scene.foe)."
                )
                .fixedSize(horizontal: false, vertical: true)
              }
              if !s.scene.sea {
                ForEach(s.objectives) { obj in
                  Button {
                    s.jump(obj.pos)
                  } label: {
                    HStack {
                      Image(systemName: "diamond.fill").foregroundStyle(Color.orange)
                      Text(obj.name).bold()
                      Spacer()
                      Text(obj.lost ? s.scene.foe : s.scene.side).foregroundStyle(
                        obj.lost ? Color.rust : .army)
                    }
                  }.buttonStyle(.plain)
                }
              }
            }
            if s.result == 0 && !(s.scene.series && s.automatic) { commands }
            formations
            if !s.reports.isEmpty {
              caption("Field reports")
              ForEach(Array(s.reports.prefix(5).enumerated()), id: \.offset) { _, msg in
                Text(msg).font(.callout).fixedSize(horizontal: false, vertical: true)
              }
            }
            Button(s.scene.series ? "Restart battle series" : "Restart scenario") {
              s.automatic = false
              restarting = true
            }.foregroundStyle(Color.rust)
          }.padding(18).frame(maxWidth: .infinity, alignment: .leading)
        }.frame(width: 315).background(Color.paper)
        BattleMap(s: s, renderer: renderer)
      }
    }
    .overlay(alignment: .topTrailing) {
      if !matches.isEmpty {
        VStack(alignment: .leading, spacing: 0) {
          ForEach(matches) { town in
            Button {
              go(town)
            } label: {
              HStack {
                Text(town.name).bold()
                Spacer()
                Text(string(hw_country(town.id))).font(.caption)
              }.padding(8).contentShape(Rectangle())
            }.buttonStyle(.plain)
          }
        }.frame(width: 264).background(Color.paper, in: RoundedRectangle(cornerRadius: 6)).shadow(
          radius: 5
        ).padding(.top, 54).padding(.trailing, 128)
      }
    }
    .frame(minWidth: 960, minHeight: 680).foregroundStyle(Color.ink)
    .preferredColorScheme(.light)
    .onReceive(
      Timer.publish(every: s.interval, on: .main, in: .common).autoconnect()
    ) { _ in
      if s.automatic { s.advance(auto: true) }
    }
    .alert("Restart this scenario?", isPresented: $restarting) {
      Button("Restart", role: .destructive) { s.start(s.scene.id, fresh: true) }
      Button("Cancel", role: .cancel) {}
    } message: {
      Text("This replaces the saved orders for this scenario.")
    }
    .sheet(isPresented: $manual) { guide }
  }

  private func caption(_ title: String) -> some View {
    HStack {
      Text(title.uppercased()).font(.system(size: 11, weight: .bold)).tracking(1.5)
      Rectangle().frame(height: 1).opacity(0.24)
    }
  }
  private var commands: some View {
    VStack(alignment: .leading, spacing: 10) {
      caption("Orders")
      if let u = s.actor {
        VStack(alignment: .leading, spacing: 4) {
          Text(u.name + " · " + u.role).bold()
          Text(u.command + "  /  " + u.formation).font(.callout)
          Text("\(u.data.hp)/\(u.maximum) strength · \(min(3,(u.data.hp+1)/2)) of 3 steps").font(.caption)
          if s.scene.series { Text("Survived \(u.survived) prior battles").font(.caption) }
          if u.data.fordLeft > 0 {
            Text("Crossing to \(Board.label(u.data.ford)) · \(u.data.fordLeft) MP remaining")
              .font(.callout.bold()).foregroundStyle(Color.ford)
          }
        }.padding(10).frame(maxWidth: .infinity, alignment: .leading)
          .background(
            (u.enemy ? Color.rust : Color.army).opacity(0.1), in: RoundedRectangle(cornerRadius: 5))
        ForEach(s.orders.filter { $0.kind == HW_BRIDGE || $0.kind == HW_SAIL }, id: \.hex) { o in
          Button {
            s.issue(o)
          } label: {
            Text(
              o.kind == HW_BRIDGE
                ? o.bridgeAction + " → " + Board.label(o.hex)
                : "Sail to " + Board.label(o.hex) + " · \(o.value) days"
            )
            .frame(maxWidth: .infinity)
          }.controlSize(.large)
        }
        if !s.scene.sea {
          Text(
            u.neutral
              ? "Neutral until May 1940."
              : (u.enemy ? 1 : 0) != s.active
                ? "Other command"
                : u.ready
                  ? "Pick a numbered destination or attack an outlined target. Roads cost ½ MP."
                  : "Order given this turn."
          ).font(.callout)
        }
      } else {
        Text(
          s.scene.sea
            ? (hw_sailed(s.game) == 1
              ? "Convoy booked. End turn to sail." : "Select a regiment from the roster below.")
            : s.scene.west || s.scene.series
              ? (s.computer
                ? "Run AI or switch to Human to take command."
                : "Choose a " + (s.active == 0 ? "blue" : "red") + " counter to issue orders.")
              : "Choose a blue counter to move, attack or manage bridges."
        ).fixedSize(horizontal: false, vertical: true)
      }
      HStack {
        Button("Next unit") { s.next() }.keyboardShortcut("n", modifiers: [])
        Button("Undo") { s.undo() }.disabled(!s.canUndo).keyboardShortcut("z", modifiers: .command)
        Spacer()
        Button(s.scene.west || s.scene.series ? "End side" : "End turn") { s.advance(auto: false) }.buttonStyle(
          .borderedProminent
        ).tint(
          Color.ink)
      }.disabled(s.automatic || s.computer)
      if !s.scene.west && !s.scene.series {
        caption("Automated play")
        Picker("Strategy", selection: $s.policy) {
          Text("Balanced").tag(0)
          Text(s.scene.sea ? "Shortest route" : "Hold positions").tag(1)
          Text("No orders").tag(2)
        }.labelsHidden()
        HStack {
          Button {
            s.advance(auto: true)
          } label: {
            Label("Step turn", systemImage: "forward.end")
          }.disabled(s.automatic)
          Button {
            s.automatic.toggle()
          } label: {
            Label(
              s.automatic ? "Pause" : "Autoplay",
              systemImage: s.automatic ? "pause.fill" : "play.fill")
          }.buttonStyle(.borderedProminent).tint(s.automatic ? Color.rust : .army)
          Spacer()
          Button {
            s.fit()
          } label: {
            Image(systemName: "scope")
          }.help("Center scenario").keyboardShortcut("f", modifiers: [])
        }
      }
    }
  }
  private var formations: some View {
    VStack(alignment: .leading, spacing: 9) {
      caption("Order of battle")
      if !s.scene.sea {
        Picker("Formation", selection: Binding(get: { s.formation }, set: { s.focus($0) })) {
          Text("All formations").tag(Int32(-1))
          ForEach(s.groups, id: \.self) { group in
            Text(string(hw_badge(group)) + " · " + string(hw_group_name(group))).tag(group)
          }
        }.labelsHidden()
      }
      if s.result == 0 && !s.scene.sea
        && s.living.contains(where: { $0.group == s.formation && $0.ready && !s.computer })
      {
        Button("Auto-order formation") { s.issueFormation() }.controlSize(.large)
        if !s.notice.isEmpty { Text(s.notice).font(.caption) }
      }
      ForEach(s.groups.filter { s.formation < 0 || s.formation == $0 }, id: \.self) { group in
        Text(string(hw_command(group)) + " / " + string(hw_group_name(group))).font(.caption.bold())
          .foregroundStyle(Color.ink.opacity(0.82))
        ForEach(s.living.filter { $0.group == group }) { u in
          Button {
            if s.scene.sea { s.choose(u.pos) } else { s.jump(u.pos) }
          } label: {
            HStack {
              Text(s.scene.sea ? String(u.id + 1) : u.badge).font(.caption.bold()).frame(
                width: 33, height: 22
              )
              .foregroundStyle(.white).background(
                u.neutral ? Color.gray : u.enemy ? Color.rust : .army,
                in: RoundedRectangle(cornerRadius: 3))
              Text((u.maximum > 6 ? "★ " : "") + u.name).lineLimit(1)
              Spacer()
              if s.scene.sea {
                Text(
                  u.data.remaining > 0
                    ? "\((u.data.remaining+hw_speed(s.scene.id)-1)/hw_speed(s.scene.id))d → "
                      + Board.label(u.data.destination)
                    : Board.label(u.pos)
                ).font(.caption)
              } else {
                Text(u.data.fordLeft > 0 ? "Crossing" : u.data.spent == 0 ? "\(u.data.hp)/\(u.maximum)" : "Acted").font(.caption)
              }
            }.padding(3).background(s.selected == u.pos ? Color.brass.opacity(0.5) : .clear)
              .contentShape(Rectangle())
          }.buttonStyle(.plain)
        }
      }
    }
  }
  private var guide: some View {
    ScrollView {
      VStack(alignment: .leading, spacing: 16) {
        Text("Field manual").font(.largeTitle.bold())
        if s.scene.series {
          Text("Watch both sides or pause to command the active color. Next battle resolves the rest of this fight automatically. Replay keeps the opening roster. Jumping rebuilds the preceding fights of that campaign with balanced AI.")
          Text("The attacker must meet the listed objective at the deadline. Wiping out a force wins immediately. From round three, a weaker force with 11 strength or less withdraws at the end of a round if losing on objectives. Each win earns one campaign point.")
          Text("Survivors recover up to two points per battle. After two and four survivals, their strength limit rises to seven and eight. Destroyed regiments retire. Fresh units fill the vacancies. Each 20-battle campaign has its own roster.")
        }
        if s.scene.west {
          Text(
            "Allies are blue and Axis red. Choose Human for either or both commands, or set an AI strategy. End side hands over and runs an assigned computer. Run AI stops at a human turn. Step side delegates one turn. Both AIs enable fast simulation."
          )
          Text(
            "Dates advance faster between offensives. Supplies give two reserves per date. A resting unit spends one to heal a point. Air cover competes for a combat bonus at an advantage of four. The printed 1939 borders stay fixed. The objective list tracks control."
          )
        }
        Text(
          "Each regiment occupies one hex, 5 miles corner to corner. Six strength points form three battalion-sized steps. Higher commands are historical. Sector names, deployments and scenario strengths are simplified."
        )
        Text(
          "Drag or swipe to pan. Pinch, use a mouse wheel or press + and − on the map to zoom. F centers your forces. Pick a formation to highlight its regiments. Hover over numbered destinations to see the least-cost path. Auto-order formation directs only the highlighted formation. Blue and red arrows show recent moves and attacks."
        )
        Text(
          "A regiment gets one order per turn. Infantry moves two points, cavalry and motorized units three. Road steps cost ½, fields and cities one, woods and hills two, mountains and marshes three. Gold markers follow roads. A gold rim indicates a mixed route. Numbers are total costs."
        )
        Text(
          "Violet markers show unbridged crossings. Add 3 MP to the terrain cost. The unit stays on the near bank and pays automatically each turn until it crosses. This also applies to an advance after combat. If the landing hex is occupied, the crossing is cancelled. Intact bridges cost ½ MP. Select a ready unit on either bank and click the red scissors to blow the bridge or the green + to repair it. Either action takes one order. A destroyed bridge blocks both sides. Undo is available until the turn ends."
        )
        Text(
          "Adjacent attacks inflict three points. Support adds one. Cover and river defenses each subtract one. A surviving defender returns one hit. In the original Saar and Carentan scenarios, resting defenders recover one point and losing all objectives or all defending regiments ends the defense."
        )
        Text(
          "Channel build-up is a transport exercise. Select a regiment and port. Send one convoy each day. Longer routes need an early start. Autoplay runs the remaining orders, then advances the day. Balanced reinforces open objectives or prioritizes long crossings. Hold attacks in place. No orders runs a passive test."
        )
        Button("Close") { manual = false }.keyboardShortcut(.defaultAction)
      }.padding(28).frame(width: 540)
    }.frame(width: 550, height: 590)
  }
}
