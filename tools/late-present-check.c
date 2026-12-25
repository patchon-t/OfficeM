/* late-present-check.c: ทดสอบแพตช์ 0008
 *
 * วาดหน้าต่างลูกด้วย Vulkan ครั้งเดียวแล้วอยู่เฉย ๆ แบบที่ Office ทำ แล้วอ่านสีจากหน้าจอจริง
 * รันพร้อม LD_PRELOAD=late-present.so SLOW_MS=20 ซึ่งหน่วงภาพก่อนถึง X server เหมือน GPU ที่ยังวาดไม่เสร็จ
 * ต้องมี Vulkan (lavapipe ก็ได้) และ window manager ผ่านแล้วไม่ได้แปลว่า Office ใช้ได้
 *
 *   late-present-check.exe [จำนวนรอบ]     พิมพ์ "late present ok" เมื่อผ่าน
 */
#define VK_USE_PLATFORM_WIN32_KHR
#define VK_NO_PROTOTYPES
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <vulkan/vulkan.h>
#define F(n) PFN_##n n = (PFN_##n)vkGetInstanceProcAddr(inst,#n)
static PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr;
static VkInstance inst; static VkPhysicalDevice pd; static VkDevice dev; static VkQueue q; static VkCommandPool pool;
static void pump(DWORD ms){DWORD e=GetTickCount()+ms;MSG m;do{while(PeekMessageW(&m,0,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}Sleep(2);}while((LONG)(e-GetTickCount())>0);}
struct sc{HWND w;VkSurfaceKHR s;VkSwapchainKHR c;VkImage im[8];uint32_t n;int cw,ch;};
static void mk(struct sc*x,HWND w){
 F(vkCreateWin32SurfaceKHR);F(vkCreateSwapchainKHR);F(vkGetSwapchainImagesKHR);F(vkGetPhysicalDeviceSurfaceCapabilitiesKHR);
 VkSurfaceCapabilitiesKHR cap;RECT r;
 VkWin32SurfaceCreateInfoKHR si={VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};si.hinstance=GetModuleHandleW(0);si.hwnd=w;
 x->w=w;vkCreateWin32SurfaceKHR(inst,&si,0,&x->s);vkGetPhysicalDeviceSurfaceCapabilitiesKHR(pd,x->s,&cap);GetClientRect(w,&r);x->cw=r.right;x->ch=r.bottom;
 VkSwapchainCreateInfoKHR ci={VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};ci.surface=x->s;ci.minImageCount=cap.minImageCount>3?cap.minImageCount:3;
 ci.imageFormat=VK_FORMAT_B8G8R8A8_UNORM;ci.imageExtent.width=r.right;ci.imageExtent.height=r.bottom;ci.imageArrayLayers=1;ci.imageUsage=VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 ci.preTransform=VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;ci.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;ci.presentMode=VK_PRESENT_MODE_IMMEDIATE_KHR;ci.clipped=VK_FALSE;
 VkResult e=vkCreateSwapchainKHR(dev,&ci,0,&x->c);if(e){printf("swapchain %d\n",e);exit(2);}x->n=8;vkGetSwapchainImagesKHR(dev,x->c,&x->n,x->im);}
static void present(struct sc*x,float r,float g,float b,int load){
 F(vkCreateFence);F(vkCreateSemaphore);F(vkAcquireNextImageKHR);F(vkWaitForFences);F(vkAllocateCommandBuffers);F(vkBeginCommandBuffer);F(vkEndCommandBuffer);F(vkCmdPipelineBarrier);F(vkCmdClearColorImage);F(vkQueueSubmit);F(vkQueuePresentKHR);
 uint32_t i;VkFence f;VkSemaphore sem;VkFenceCreateInfo fi={VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};VkSemaphoreCreateInfo se={VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
 vkCreateFence(dev,&fi,0,&f);vkCreateSemaphore(dev,&se,0,&sem);vkAcquireNextImageKHR(dev,x->c,-1,0,f,&i);vkWaitForFences(dev,1,&f,1,-1);
 VkCommandBufferAllocateInfo ai={VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ai.commandPool=pool;ai.commandBufferCount=1;VkCommandBuffer cb;vkAllocateCommandBuffers(dev,&ai,&cb);
 VkCommandBufferBeginInfo bi={VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};vkBeginCommandBuffer(cb,&bi);
 VkImageMemoryBarrier m={VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};m.image=x->im[i];m.subresourceRange=(VkImageSubresourceRange){1,0,1,0,1};m.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;m.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
 vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,0,0,0,1,&m);
 VkClearColorValue c={{r,g,b,1}};for(int k=0;k<=load;k++)vkCmdClearColorImage(cb,x->im[i],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&c,1,&m.subresourceRange);
 m.oldLayout=m.newLayout;m.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;m.srcAccessMask=m.dstAccessMask;m.dstAccessMask=0;
 vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,0,0,0,1,&m);vkEndCommandBuffer(cb);
 VkSubmitInfo s={VK_STRUCTURE_TYPE_SUBMIT_INFO};s.commandBufferCount=1;s.pCommandBuffers=&cb;s.signalSemaphoreCount=1;s.pSignalSemaphores=&sem;vkQueueSubmit(q,1,&s,0);
 VkPresentInfoKHR p={VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};p.waitSemaphoreCount=1;p.pWaitSemaphores=&sem;p.swapchainCount=1;p.pSwapchains=&x->c;p.pImageIndices=&i;vkQueuePresentKHR(q,&p);}
static COLORREF px(HWND w){POINT p={40,40};ClientToScreen(w,&p);HDC d=GetDC(0);COLORREF c=GetPixel(d,p.x,p.y);ReleaseDC(0,d);return c;}
int main(int argc,char**argv){
 int rounds=argc>1?atoi(argv[1]):10,load=argc>2?atoi(argv[2]):0,bad_first=0,bad_last=0,later=0;
 HMODULE h=LoadLibraryA("vulkan-1.dll");vkGetInstanceProcAddr=(void*)GetProcAddress(h,"vkGetInstanceProcAddr");
 const char*ie[]={"VK_KHR_surface","VK_KHR_win32_surface"},*de[]={"VK_KHR_swapchain"};
 F(vkCreateInstance);VkInstanceCreateInfo ii={VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};ii.enabledExtensionCount=2;ii.ppEnabledExtensionNames=ie;if(vkCreateInstance(&ii,0,&inst)){puts("no instance");return 2;}
 {F(vkEnumeratePhysicalDevices);F(vkCreateDevice);F(vkGetDeviceQueue);F(vkCreateCommandPool);uint32_t n=1;vkEnumeratePhysicalDevices(inst,&n,&pd);if(!n){puts("no device");return 2;}float pr=1;
 VkDeviceQueueCreateInfo qi={VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};qi.queueCount=1;qi.pQueuePriorities=&pr;VkDeviceCreateInfo di={VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};di.queueCreateInfoCount=1;di.pQueueCreateInfos=&qi;di.enabledExtensionCount=1;di.ppEnabledExtensionNames=de;
 vkCreateDevice(pd,&di,0,&dev);vkGetDeviceQueue(dev,0,0,&q);VkCommandPoolCreateInfo ci={VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};vkCreateCommandPool(dev,&ci,0,&pool);}
 WNDCLASSW c={0};c.lpfnWndProc=DefWindowProcW;c.lpszClassName=L"vkt";c.hInstance=GetModuleHandleW(0);RegisterClassW(&c);
 for(int k=0;k<rounds;k++){
  HWND top=CreateWindowW(L"vkt",L"t",WS_OVERLAPPEDWINDOW|WS_VISIBLE|WS_CLIPCHILDREN,60,60,900,600,0,0,c.hInstance,0);pump(400);
  HWND ch=CreateWindowW(L"vkt",L"c",WS_CHILD|WS_VISIBLE,0,0,800,200,top,0,c.hInstance,0);pump(100);
  struct sc x;mk(&x,ch);present(&x,1,0,0,load);pump(700);COLORREF a=px(ch);
  present(&x,0,1,0,load);pump(700);COLORREF b=px(ch);
  {HWND o=CreateWindowW(L"vkt",L"o",WS_OVERLAPPEDWINDOW|WS_VISIBLE,0,0,1200,750,0,0,c.hInstance,0);pump(600);DestroyWindow(o);}pump(1500);COLORREF b2=px(ch);
  if(a!=RGB(255,0,0))bad_first++;if(b!=RGB(0,255,0))bad_last++;if(b2!=RGB(0,255,0))later++;
  printf("round %d: first %06lx last %06lx after cover %06lx\n",k,a,b,b2);fflush(stdout);DestroyWindow(top);pump(50);}
 printf("missing first frame %d, missing last frame %d, missing after cover %d of %d\n",bad_first,bad_last,later,rounds);if(!bad_first&&!bad_last&&!later)puts("late present ok");fflush(stdout);ExitProcess(bad_first||bad_last||later);}
