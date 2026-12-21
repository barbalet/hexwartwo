import MetalKit
import SwiftUI

// The C grid occupies one RGBA8Uint texel per cell. No JPEG is loaded.
// A full-screen triangle shades each visible pixel in constant time.
final class TerrainRenderer: NSObject, MTKViewDelegate {
  let queue: MTLCommandQueue
  let pipeline: MTLRenderPipelineState
  let map: MTLTexture
  var camera = Camera()
  static let source = """
    #include <metal_stdlib>
    using namespace metal;
    vertex float4 boardVertex(uint i [[vertex_id]]) {
        float2 v[3]={float2(-1,-1),float2(3,-1),float2(-1,3)};
        return float4(v[i],0,1);
    }
    float3 color(uint x){
        return float3((x>>16)&255,(x>>8)&255,x&255)/255.;
    }
    bool wet(uint t){return t=='s'||t=='l'||t=='o'||t=='c';}
    float3 ground(uint t){
        switch(t){
          case 'p':return color(0xdedbb0);
          case 'f':return color(0x8fae80);
          case 'h':return color(0xc7b37b);
          case 'a':return color(0xbaa48c);
          case 'm':return color(0xaf8861);
          case 'd':return color(0xe8c48b);
          case 'w':return color(0x91bc9d);
          case 's':return color(0x7ab1bc);
          case 'l':return color(0x8bc4ca);
          case 'c':return color(0xacd4ce);
          default:return color(0x6095a7);
        }
    }
    float stroke(float d,float halfWidth,float aa){
        return 1.-smoothstep(halfWidth-aa,halfWidth+aa,d);
    }
    // Distances in fractions of one hex radius. Keep the symbols behind roads.
    float3 pine(float3 rgb, float2 p, float aa) {
        float trunk=max(abs(p.x)-.023,abs(p.y-.12)-.09);
        float crown=min(max(abs(p.x)*2.-p.y-.39,p.y+.11),
                        max(abs(p.x)*2.-p.y-.28,p.y-.08));
        float3 fill=p.x<0. ? color(0x96b480):color(0x547b50);
        rgb=mix(rgb,color(0x3d6446),1.-smoothstep(-aa,aa,min(trunk,crown-.021)));
        return mix(rgb,fill,1.-smoothstep(-aa,aa,crown+.015));
    }
    float3 peak(float3 rgb, float2 p, float aa, bool snow) {
        float d=max(abs(p.x)*1.45-p.y-.39,p.y-.26);
        float3 fill=p.x<-.09*p.y ? color(0xe3c18d):color(0x956944);
        if(snow&&p.y<-.12-.05*sin(p.x*33.))fill=color(0xfff6df);
        rgb=mix(rgb,color(0x6e533d),1.-smoothstep(-aa,aa,d-.027));
        return mix(rgb,fill,1.-smoothstep(-aa,aa,d+.013));
    }
    float3 terrainDetail(float3 rgb, uint t, float2 p, float aa){
        if(t=='f'){
            rgb=pine(rgb,(p-float2(-.27,.11))*1.15,aa);
            rgb=pine(rgb,p-float2(.27,.12),aa);
            return pine(rgb,p-float2(-.02,-.11),aa);
        }
        if(t=='m'||t=='a'){
            rgb=peak(rgb,(p-float2(.24,.08))*1.35,aa,t=='a');
            return peak(rgb,p+float2(.15,0),aa,t=='a');
        }
        if(t=='h'){
            float a=abs(p.x+.14),b=abs(p.x-.12);
            float d=min(max(abs(p.y+.21-1.7*a*a),a-.31),max(abs(p.y-.03-1.5*b*b),b-.34));
            return mix(rgb,color(0x8d6c3e),stroke(d,.025,aa));
        }
        if(t=='w'){
            float d=max(abs(p.x)-.4,min(abs(p.y),abs(p.y-.16)));
            float reed=max(abs(p.y+.15)-.15,min(abs(p.x),abs(abs(p.x)+p.y*.77)));
            return mix(rgb,color(0x426853),stroke(min(d,reed),.025,aa));
        }
        return rgb;
    }
    fragment float4 boardFragment(float4 pix [[position]],
          texture2d<uint,access::read> map [[texture(0)]],
          constant float4 &view [[buffer(0)]],constant float2 &size [[buffer(1)]]) {
        float2 xy=view.xy+(pix.xy-size*.5)/view.z;
        const float S=1.73205081;
        float best=4.;
        int2 id=int2(-1);
        float2 local=0.;
        int first=int(floor(xy.y/1.5));
        for(int r=first;r<=first+1;r++){
            int c=int(round(xy.x/S-float(r&1)*.5));
            float2 delta=xy-float2(S*(float(c)+float(r&1)*.5),float(r)*1.5);
            float d=dot(delta,delta);
            if(d<best){best=d;id=int2(c,r);local=delta;}
        }
        int2 dim=int2(map.get_width(),map.get_height());
        if(any(id<0)||any(id>=dim))return float4(color(0x1e393c),1.);
        uint4 cell=map.read(uint2(id));
        float3 rgb=ground(cell.r)+float((id.x*137+id.y*59+id.x*id.y)%11-5)/255.;
        const float2 dir[6]={float2(.5,-.8660254),float2(1,0),float2(.5,.8660254),
                             float2(-.5,.8660254),float2(-1,0),float2(-.5,-.8660254)};
        float distance=2.,road=2.;
        int side=0;
        for(int j=0;j<6;j++){
            float along=dot(local,dir[j]),e=S*.5-along;
            if(e<distance){distance=e;side=j;}
            if(cell.b&(1u<<j))road=min(road,length(local-dir[j]*clamp(along,0.,S*.5)));
        }
        float aa=.65/view.z;
        if(view.w>14. && cell.b==0u && all(abs(local)<.62))
            rgb=mix(rgb,terrainDetail(rgb,cell.r,local,aa),.79*smoothstep(14.,25.,view.w));
        if(view.w>4.)rgb=mix(rgb,color(0x304a40),stroke(distance,max(.009,.29/view.w),aa)*.45);
        int offset=id.y&1;
        int2 steps[6]={int2(offset,-1),int2(1,0),int2(offset,1),
                       int2(offset-1,1),int2(-1,0),int2(offset-1,-1)};
        int2 other=id+steps[side];
        if(all(other>=0)&&all(other<dim)){
            uint4 adj=map.read(uint2(other));
            if(wet(cell.r)!=wet(adj.r))rgb=mix(rgb,color(0x285565),stroke(distance,max(.031,.48/view.w),aa));
            else if(!wet(cell.r)&&cell.g!=adj.g)
                rgb=mix(rgb,color(0x993626),stroke(distance,max(.062,.65/view.w),aa));
        }
        if(cell.a&(1u<<side))
            rgb=mix(rgb,color(0x10668e),stroke(distance,max(.042,.46/view.w),aa));
        if(cell.b){
            rgb=mix(rgb,color(0x432619),stroke(road,max(.108,.94/view.w),aa));
            rgb=mix(rgb,color(0xffba36),stroke(road,max(.055,.41/view.w),aa));
        }
        return float4(rgb,1.);
    }
    """
  init(device: MTLDevice) throws {
    let library = try device.makeLibrary(source: Self.source, options: nil)
    let d = MTLRenderPipelineDescriptor()
    d.vertexFunction = library.makeFunction(name: "boardVertex")
    d.fragmentFunction = library.makeFunction(name: "boardFragment")
    d.colorAttachments[0].pixelFormat = .bgra8Unorm
    pipeline = try device.makeRenderPipelineState(descriptor: d)
    queue = device.makeCommandQueue()!
    let td = MTLTextureDescriptor.texture2DDescriptor(
      pixelFormat: .rgba8Uint, width: Board.width, height: Board.height, mipmapped: false)
    td.usage = .shaderRead
    map = device.makeTexture(descriptor: td)!
    super.init()
    let region = MTLRegionMake2D(0, 0, Board.width, Board.height)
    Board.pixels.withUnsafeBytes {
      map.replace(
        region: region, mipmapLevel: 0, withBytes: $0.baseAddress!, bytesPerRow: 4 * Board.width)
    }
  }
  func render(
    _ command: MTLCommandBuffer, _ pass: MTLRenderPassDescriptor, size: CGSize, scale: Double
  ) {
    guard let enc = command.makeRenderCommandEncoder(descriptor: pass) else { return }
    var uniforms = SIMD4<Float>(
      Float(camera.center.x), Float(camera.center.y), Float(camera.radius * scale),
      Float(camera.radius))
    var screen = SIMD2<Float>(Float(size.width), Float(size.height))
    enc.setRenderPipelineState(pipeline)
    enc.setFragmentTexture(map, index: 0)
    enc.setFragmentBytes(&uniforms, length: 16, index: 0)
    enc.setFragmentBytes(&screen, length: 8, index: 1)
    enc.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: 3)
    enc.endEncoding()
  }
  func mtkView(_ view: MTKView, drawableSizeWillChange size: CGSize) {}
  func draw(in view: MTKView) {
    guard let command = queue.makeCommandBuffer(), let pass = view.currentRenderPassDescriptor,
      let drawable = view.currentDrawable, view.bounds.width > 0
    else { return }
    render(
      command, pass, size: view.drawableSize, scale: view.drawableSize.width / view.bounds.width)
    command.present(drawable)
    command.commit()
  }
}

struct Terrain: NSViewRepresentable {
  let camera: Camera
  let renderer: TerrainRenderer
  func makeNSView(context: Context) -> MTKView {
    let v = MTKView(frame: .zero, device: renderer.queue.device)
    v.isPaused = true
    v.enableSetNeedsDisplay = true
    v.delegate = renderer
    return v
  }
  func updateNSView(_ view: MTKView, context: Context) {
    renderer.camera = camera
    view.needsDisplay = true
  }
}
