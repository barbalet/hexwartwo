// Draw the same hex compass as the web title, using macOS vector paths.
import AppKit

let output = URL(fileURLWithPath: CommandLine.arguments[1])
for base in [16,32,128,256,512] {
    for ratio in [1,2] {
        let side=base*ratio
        let bitmap=NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:side,pixelsHigh:side,
            bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:0,bitsPerPixel:0)!
        NSGraphicsContext.current=NSGraphicsContext(bitmapImageRep:bitmap)!
        let ctx=NSGraphicsContext.current!.cgContext
        ctx.scaleBy(x:CGFloat(side)/1024,y:CGFloat(side)/1024)
        let gold=NSColor(srgbRed:0.99,green:0.79,blue:0.45,alpha:1)
        let panel=NSBezierPath(roundedRect:NSRect(x:70,y:70,width:884,height:884),xRadius:198,yRadius:198)
        NSColor(srgbRed:0.09,green:0.2,blue:0.21,alpha:1).setFill()
        panel.fill()
        let ring=NSBezierPath()
        for k in 0..<6 {
            let a=Double(k)*Double.pi/3
            let p=NSPoint(x:512+337*sin(a),y:512+337*cos(a))
            if k==0 {ring.move(to:p)}else{ring.line(to:p)}
        }
        ring.close()
        gold.setStroke();ring.lineWidth=30;ring.stroke()
        for k in 0..<8 {
            ctx.saveGState()
            ctx.translateBy(x:512,y:512)
            ctx.rotate(by: Double(k)*Double.pi/4)
            let needle=NSBezierPath()
            needle.move(to:.zero)
            needle.line(to:NSPoint(x:-42,y:38))
            needle.line(to:NSPoint(x:0,y:k%4==0 ? 249:195))
            needle.line(to:NSPoint(x:42,y:38))
            needle.close()
            (k==0 ? NSColor.systemRed:gold).setFill();needle.fill()
            ctx.restoreGState()
        }
        NSGraphicsContext.current=nil
        let path="icon_\(base)x\(base)"+(ratio==2 ? "@2x":"")+".png"
        try bitmap.representation(using:.png,properties:[:])!.write(to:output.appendingPathComponent(path))
    }
}
