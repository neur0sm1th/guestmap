import { defineConfig } from "vite";
import { mockApi } from "./mock/mockApi.ts";

// During `npm run dev`, the mock plugin answers /api/* the way the ESP32 will,
// following docs/api/api-v1.md. `npm run build` produces plain static files.
export default defineConfig({
  plugins: [mockApi()],
  build: {
    rollupOptions: {
      // Two pages: the map and the About page.
      input: {
        main: "index.html",
        about: "about.html",
      },
    },
  },
});
