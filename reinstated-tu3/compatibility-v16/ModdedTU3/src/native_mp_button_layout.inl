// Included after the shared native XUI helpers. DarkButton resizes text_Label
// with its owner, but its two authored figure children have no size anchors.
// Scale those figures only: scaling the whole visual also stretches the font.
struct MpButtonVisualLayout {
 uint32_t owner=0,visual=0;
 std::array<uint32_t,2> handles{},elements{};
 std::array<float,2> widths{},heights{};
 float fittedWidth=0.f,fittedHeight=0.f;
};
std::map<uint32_t,MpButtonVisualLayout> mpButtonVisualLayouts;

void MpResetButtonVisualLayouts(){mpButtonVisualLayouts.clear();}

bool MpFitButtonVisual(PPCContext& c,uint8_t* base,uint32_t handle){
 if(!handle)return false;
 const auto owner=Element(c,handle,base);
 if(!Valid(owner,240))return false;
 const float width=std::bit_cast<float>(REX_LOAD_U32(owner+12));
 const float height=std::bit_cast<float>(REX_LOAD_U32(owner+16));
 if(!std::isfinite(width)||!std::isfinite(height)||width<16.f||height<12.f||
    width>1280.f||height>720.f)return false;
 auto& layout=mpButtonVisualLayouts[handle];
 bool valid=layout.owner==owner&&Valid(layout.visual,240);
 for(unsigned i=0;valid&&i<2;++i)
  valid=Valid(layout.elements[i],240)&&
        REX_LOAD_U32(layout.elements[i])==layout.handles[i]&&
        REX_LOAD_U32(layout.elements[i]+40)==layout.visual;
 if(!valid){
  layout={};
  const auto visualHandle=Child(c,handle,u"DarkButton",base);
  const auto visual=Element(c,visualHandle,base);
  if(!Valid(visual,240)||REX_LOAD_U32(visual+40)!=owner)return false;
  MpButtonVisualLayout found;found.owner=owner;found.visual=visual;
  constexpr std::u16string_view names[]{u"box_outline",u"button fill"};
  for(unsigned i=0;i<2;++i){
   const auto shape=Child(c,visualHandle,names[i],base);
   const auto e=Element(c,shape,base);
   if(!Valid(e,240)||REX_LOAD_U32(e+40)!=visual)return false;
   const float w=std::bit_cast<float>(REX_LOAD_U32(e+12));
   const float h=std::bit_cast<float>(REX_LOAD_U32(e+16));
   if(!std::isfinite(w)||!std::isfinite(h)||w<=0.f||h<=0.f)return false;
   found.handles[i]=REX_LOAD_U32(e);found.elements[i]=e;
   found.widths[i]=w;found.heights[i]=h;
  }
  layout=found;
 }
 if(layout.fittedWidth==width&&layout.fittedHeight==height)return true;
 const auto vector=c.r1.u32+96;
 for(unsigned i=0;i<2;++i){
  // The native shapes start at approximately (2,2) and (1,1). Keep their
  // authored positions, including native focus animations, and fit inside
  // the owner. These dimensions stay intrinsic, so repeated calls cannot
  // multiply an already-applied scale or progressively distort the frame.
  const float inset=i?2.f:4.f;
  REX_STORE_U32(vector,std::bit_cast<uint32_t>((width-inset)/layout.widths[i]));
  REX_STORE_U32(vector+4,std::bit_cast<uint32_t>((height-inset)/layout.heights[i]));
  REX_STORE_U32(vector+8,std::bit_cast<uint32_t>(1.f));
  c.r3.u64=layout.handles[i];c.r4.u64=vector;
  sub_8278A8D8(c,base); // XuiElementSetScale; also invalidates its transform.
  if(c.r3.s32<0)return false;
 }
 layout.fittedWidth=width;layout.fittedHeight=height;
 return true;
}
